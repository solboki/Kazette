#!/usr/bin/python3 -I
"""Faux serveur Nextcloud News (API v1-3) pour essayer Kazette sans toucher à un vrai compte.
Identifiant : test, mot de passe : test. Usage : serveur.py [port]"""
import base64, json, os, re, struct, sys, time, zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8099
BASE = f"http://127.0.0.1:{PORT}"
AUTH = "Basic " + base64.b64encode(b"test:test").decode()
now = int(time.time())

folders = [{"id": 1, "name": "Actualités"}, {"id": 2, "name": "Linux et logiciels libres"}]
feeds = [{"id": i, "url": f"{BASE}/flux/{i}", "title": t, "folderId": d, "faviconLink": f"{BASE}/icone/{i}.png" if i % 3 else None}
         for i, (t, d) in enumerate([("Le Quotidien", 1), ("Courrier du soir", 1), ("Planète KDE", 2), ("Journal du noyau", 2),
                                     ("Carnets de cuisine", None), ("Photographies", None)], 1)]
TITRES = ["La nouvelle ligne de tramway ouvrira au printemps, avec six mois d'avance", "Pourquoi les bibliothèques restent ouvertes la nuit",
          "Plasma : ce qui change dans la prochaine version", "Un correctif attendu pour la gestion de l'énergie",
          "Tarte aux poires &amp; noisettes, la version rapide", "Lumière d'hiver sur la Loire", "Entretien : « Réparer coûte moins cher que remplacer »",
          "Cinq outils libres pour trier ses photos"]
P = "<p>Le projet avance plus vite que prévu. Les équipes ont travaillé tout l'été, et les premiers essais donnent des résultats encourageants pour la suite du calendrier.</p>"
CORPS = (f'<p style="color:red" onclick="alert(1)">Premier paragraphe avec un <a href="/relatif">lien relatif</a>, du <b>gras</b> et du <code>code</code>.</p>'
         f'<img src="{BASE}/image/%d.png" width="1200" height="700" alt="illustration"><script>document.title="PIRATE"</script>' + P * 3 +
         '<h2>Un intertitre</h2><blockquote><p>Une citation assez longue pour occuper plus d’une ligne dans la colonne de lecture.</p></blockquote>' + P * 2 +
         '<ul><li>Premier point</li><li>Second point</li></ul><pre><code>sudo dnf upgrade --refresh</code></pre>'
         '<iframe src="https://www.youtube.com/embed/abcdefghijk"></iframe>'
         f'<table><tr><th>Mois</th><th>Voyageurs</th></tr><tr><td>Mai</td><td>12 400</td></tr></table><img src="{BASE}/pixel.gif" width="1" height="1">' + P * 4)
items = []
for n in range(120):
    f = n % 6 + 1
    items.append({"id": n + 1, "guid": f"g{n}", "guidHash": f"h{n}", "url": f"{BASE}/article/{n+1}", "title": TITRES[n % 8] + (f" ({n // 8 + 1})" if n > 7 else ""),
                  "author": "Camille Durand" if n % 2 else "", "pubDate": now - n * 2700 - 120, "body": CORPS % (n % 7) if n % 5 else P,
                  "feedId": f, "unread": n % 3 != 2, "starred": n % 11 == 0, "lastModified": now, "enclosureMime": None, "enclosureLink": None})
journal = []

def png(n, w=600, h=350):
    """Dégradé simple, sans dépendance."""
    import colorsys
    a, b = (colorsys.hls_to_rgb(((n * 51 + d) % 360) / 360, l, .55) for d, l in ((0, .72), (45, .38)))
    lignes = b"".join(b"\0" + bytes(int(255 * (a[c] + (b[c] - a[c]) * (x / w + y / h) / 2)) for x in range(w) for c in range(3)) for y in range(h))
    bloc = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
    return b"\x89PNG\r\n\x1a\n" + bloc(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + bloc(b"IDAT", zlib.compress(lignes)) + bloc(b"IEND", b"")
images = [png(n) for n in range(7)]

class H(BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def send(self, code, body=b"", mime="application/json"):
        if not isinstance(body, bytes): body = json.dumps(body).encode()
        self.send_response(code); self.send_header("Content-Type", mime); self.send_header("Content-Length", str(len(body))); self.end_headers(); self.wfile.write(body)
    def handle_all(self):
        u = urlparse(self.path); q = parse_qs(u.query); n = int(self.headers.get("Content-Length") or 0)
        data = json.loads(self.rfile.read(n) or b"{}") if n else {}
        journal.append([self.command, u.path, data])
        if u.path == "/journal": return self.send(200, {"journal": journal, "items": [{k: i[k] for k in ("id", "unread", "starred")} for i in items], "feeds": feeds, "folders": folders})
        if u.path == "/ajoute":  # deux nouveaux articles, comme si des sites venaient de publier
            for titre, f in (("Tout nouvel article <du soir> & suite", 1), ("Une autre nouvelle", 3)):
                n = len(items) + 1
                items.append({**items[0], "id": n, "guid": f"g{n}", "guidHash": f"h{n}", "url": f"{BASE}/article/{n}", "title": titre, "feedId": f,
                              "pubDate": int(time.time()), "unread": True, "starred": False, "lastModified": int(time.time())})
            return self.send(200, {})
        if m := re.match(r"/(image|icone)/(\d+)\.png", u.path): return self.send(200, images[int(m[2]) % 7], "image/png")
        if u.path == "/connexion":  # ouvre une session d'abonné
            self.send_response(200); self.send_header("Set-Cookie", "abonne=oui; Path=/"); self.send_header("Content-Type", "text/html"); self.end_headers(); return self.wfile.write(b"<h1>Bienvenue</h1>")
        if u.path.startswith("/article/") and "abonne=oui" in (self.headers.get("Cookie") or ""):  # la fin du texte vient d'un script
            return self.send(200, f"""<html><head><title>Article</title></head><body><nav>menu</nav><article id=a><h1>Article abonné</h1><div class=offre><p>MESSAGE-CACHE : cet article vous est offert, connectez-vous ou abonnez-vous pour le lire, puis inscrivez-vous.</p></div>
<ul><li><a href="/i"><span>International</span> <span>International</span></a></li><li><a href="/t">Thaïlande</a></li></ul>{P}<p><span>Article réservé aux abonnés</span></p>{P*7}
<p>Le musée dit : cet espace est réservé aux abonnés, GARDER-PHRASE.</p><ul><li><a href="/g">GARDER-LISTE</a></li><li><a href="/h">Autre lien</a></li></ul>{P}</article><style>.offre{{display:none}}</style>
<script>setTimeout(()=>{{const p=document.createElement("p");p.textContent="TEXTE-RESERVE aux abonnés, assez long pour compter comme un vrai paragraphe de cet article, avec des virgules, et une fin.";a.append(p)}},400)</script></body></html>""".encode(), "text/html; charset=utf-8")
        if (d := os.environ.get("PAGES")) and (m := re.match(r"/article/(\d+)$", u.path)):  # vraies pages, enregistrées en 1.html, 2.html…
            f = f"{d}/{m[1]}.html"
            if os.path.exists(f): return self.send(200, open(f, "rb").read(), "text/html; charset=utf-8")
        if u.path.startswith("/article/"): return self.send(200, f"<html><head><title>Article</title></head><body><nav>menu</nav><article><h1>Article entier</h1>{'<p>TEXTE-ENTIER ' + P[3:]}{P*8}</article></body></html>".encode(), "text/html; charset=utf-8")
        api = "/index.php/apps/news/api/v1-3/"
        if not u.path.startswith(api): return self.send(404)
        if self.headers.get("Authorization") != AUTH: return self.send(401, {"message": "non"})
        r = u.path[len(api):]
        if r in ("status", "version"): return self.send(200, {"version": "28.1.0", "warnings": {}})
        if r == "folders" and self.command == "POST":
            if any(d["name"] == data["name"] for d in folders): return self.send(409, {"message": "existe"})
            folders.append({"id": max(d["id"] for d in folders) + 1, "name": data["name"]}); return self.send(200, {"folders": folders[-1:]})
        if r == "folders": return self.send(200, {"folders": folders})
        if m := re.match(r"folders/(\d+)$", r):
            n = int(m[1])
            if self.command == "PUT" and any(d["name"] == data["name"] for d in folders): return self.send(409, {"message": "existe"})
            if self.command == "PUT": next(d for d in folders if d["id"] == n)["name"] = data["name"]
            if self.command == "DELETE": folders[:] = [d for d in folders if d["id"] != n]; feeds[:] = [f for f in feeds if f["folderId"] != n]
            return self.send(200, {})
        if (m := re.match(r"feeds/(\d+)/move$", r)) and self.command == "POST":
            next(f for f in feeds if f["id"] == int(m[1]))["folderId"] = data["folderId"]; return self.send(200, {})
        if r == "feeds" and self.command == "GET": return self.send(200, {"feeds": feeds, "starredCount": 3})
        if r == "feeds":
            if any(f["url"] == data["url"] for f in feeds): return self.send(409, {"message": "existe"})
            feeds.append({"id": max(f["id"] for f in feeds) + 1, "url": data["url"], "title": "Flux ajouté", "folderId": data["folderId"], "faviconLink": None}); return self.send(200, {"feeds": feeds[-1:]})
        if (m := re.match(r"feeds/(\d+)$", r)) and self.command == "DELETE":
            feeds[:] = [f for f in feeds if f["id"] != int(m[1])]; return self.send(200, {})
        if r == "items": return self.send(200, {"items": [i for i in items if i["feedId"] == int(q["id"][0])]})
        if m := re.match(r"items/(read|unread|star|unstar)/multiple", r):
            ids = {int(x) for x in data.get("itemIds", data.get("items", []))}
            for i in items:
                if i["id"] in ids:
                    if "read" in m[1]: i["unread"] = m[1] == "unread"
                    else: i["starred"] = m[1] == "star"
            return self.send(200, {})
        self.send(404)
    do_GET = do_POST = do_PUT = do_DELETE = handle_all

ThreadingHTTPServer(("127.0.0.1", PORT), H).serve_forever()
