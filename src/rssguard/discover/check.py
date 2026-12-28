#!/usr/bin/env python3
"""Vérifie les flux proposés dans « Découvrir » (feeds.json).

  check.py [langue…]   signale les adresses qui ne répondent plus, ne sont pas des flux ou n'ont rien publié depuis 60 jours"""
import concurrent.futures as cf, datetime, email.utils, json, pathlib, re, socket, sys, time, urllib.request, zlib

resoudre, connus = socket.getaddrinfo, {}
def adresse(hote, port, *a, **k):
    # Trop de demandes à la fois font échouer la résolution de noms : on garde les réponses et on réessaie.
    for n in range(4):
        if (hote, port) in connus: break
        try: connus[hote, port] = resoudre(hote, port, *a, **k)
        except socket.gaierror:
            if n == 3: raise
            time.sleep(1 + n)
    return connus[hote, port]
socket.getaddrinfo = adresse

def dates(texte):
    for d in re.findall(r"<(?:pubDate|updated|published|dc:date)[^>]*>\s*(?:<!\[CDATA\[)?\s*([^<\]]+)", texte):
        for lire in (email.utils.parsedate_to_datetime, lambda x: datetime.datetime.fromisoformat(x.replace("Z", "+00:00"))):
            try: yield lire(d.strip()).timestamp(); break
            except Exception: pass

def examiner(flux):
    try:
        demande = urllib.request.Request(flux[3], headers={"User-Agent": "Mozilla/5.0 (X11; Linux x86_64) FeedReader/1.0", "Accept": "*/*"})
        with urllib.request.urlopen(demande, timeout=12) as r: brut = r.read(4_000_000)
        if brut[:2] == b"\x1f\x8b": brut = zlib.decompressobj(31).decompress(brut)
        texte = brut.decode("utf8", "replace")
        if not re.search(r"<(rss|feed|rdf:RDF)\b", texte[:5000]): return "pas un flux"
        if not re.search(r"<(item|entry)\b", texte): return "vide"
        recent = max((d for d in dates(texte) if d < time.time() + 172800), default=None)
        if recent and time.time() - recent > 60 * 86400: return f"rien depuis {int((time.time() - recent) / 86400)} jours"
    except Exception as e: return f"{type(e).__name__} {e}"[:80]

catalogue = json.loads((pathlib.Path(__file__).parent / "feeds.json").read_text())
tous = [(l, c, *f) for l, cats in catalogue.items() if not sys.argv[1:] or l in sys.argv[1:] for c, fs in cats.items() for f in fs]
with cf.ThreadPoolExecutor(14) as p: soucis = [(f, r) for f, r in zip(tous, p.map(examiner, tous)) if r]
for f, r in soucis: print(*f, ":", r)
print(len(tous), "flux,", len(soucis), "à revoir")
