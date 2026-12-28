#!/usr/bin/env python3
"""Catalogues de traduction de l'interface de Kazette.

  catalogues.py extraire   met à jour textes.json depuis le code (demande lupdate-qt6)
  catalogues.py produire   écrit ../kazette_<langue>.ts et le lanceur depuis <langue>.json

Un fichier <langue>.json associe chaque texte anglais à sa traduction ; un texte contenant %n
reçoit la liste des formes du pluriel, dans l'ordre attendu par Qt."""
import json, pathlib, subprocess, sys, tempfile
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape

ICI = pathlib.Path(__file__).resolve().parent
RACINE = ICI.parent.parent
SOURCES = ["src/rssguard/qml", "src/rssguard/front", "src/librssguard-nextcloud/src/nextcloudserviceroot.cpp",
           "src/librssguard-nextcloud/src/nextcloudserviceentrypoint.cpp"]
# Nombre de formes du pluriel dans Qt.
FORMES = dict(cs=3, da=2, de=2, en_GB=2, en_US=2, es=2, fi=2, fr=2, gl=2, id=1, it=2, ja=1, lt=3, nl=2, pl=3,
              pt_BR=2, pt=2, ru=3, sv=2, tr=1, uk=3, zh_CN=1, zh_TW=1)
LANCEUR = {"GenericName": "News Reader", "Comment": "Read your news feeds, synchronized with Nextcloud News and other services"}

def lire(chemin):
    return [(c.findtext("name"), m.findtext("source"), m.get("numerus") == "yes")
            for c in ET.parse(chemin).getroot().iter("context") for m in c.iter("message")]

def messages():
    with tempfile.TemporaryDirectory() as d:
        ts = pathlib.Path(d) / "k.ts"
        subprocess.run(["lupdate-qt6", "-silent", "-locations", "none", *SOURCES, "-ts", ts], cwd=RACINE, check=True)
        tous = lire(ts)
    moteur = {(c, s) for c, s, _ in lire(ICI.parent / "rssguard_en.ts")}
    return [m for m in tous if (m[0], m[1]) not in moteur]

def extraire():
    m = messages()
    (ICI / "textes.json").write_text(json.dumps([list(x) for x in m], ensure_ascii=False, indent=0) + "\n")
    print(len(m), "messages,", len({s for _, s, _ in m} | set(LANCEUR.values())), "textes différents")

def produire():
    msgs = [tuple(x) for x in json.loads((ICI / "textes.json").read_text())]
    erreurs, lanceur = 0, []
    for langue, n in FORMES.items():
        if langue.startswith("en_"):
            t = {"%n unread": ["%n unread"] * 2, "%n articles marked as read": ["%n article marked as read", "%n articles marked as read"],
                 "%n new articles": ["%n new article", "%n new articles"],
                 "%n feeds could not be refreshed": ["%n feed could not be refreshed", "%n feeds could not be refreshed"]}
        else:
            t = json.loads((ICI / f"{langue}.json").read_text())
            for s, num in {(s, num) for _, s, num in msgs} | {(s, False) for s in LANCEUR.values()}:
                v = t.get(s)
                formes = v if num else [v]
                if v is None or (num and (not isinstance(v, list) or len(v) != n)) or not all(isinstance(f, str) and f for f in formes):
                    print(f"{langue} : traduction absente ou mal formée : {s!r}"); erreurs += 1; continue
                for f in formes:
                    for jeton in ("%1", "%2", "%n"):
                        # Une forme au singulier peut écrire le nombre en toutes lettres.
                        if (jeton in s) != (jeton in f) and not (jeton == "%n" and num):
                            print(f"{langue} : {jeton} perdu : {s!r} -> {f!r}"); erreurs += 1
                    for touche in ("(B)", "(U)", "(K)", "(J)", "(T)", "(S)", "(M)", "(O)", "(F)", "(F5)", "F1", "(D)", "Ctrl+Q", "(Esc)"):
                        if touche in s and touche not in f and touche.strip("()") not in f:
                            print(f"{langue} : touche {touche} perdue : {f!r}"); erreurs += 1
            lanceur += [(cle, langue, t.get(s, "")) for cle, s in LANCEUR.items()]
        x = ['<?xml version="1.0" encoding="utf-8"?>', "<!DOCTYPE TS>", f'<TS version="2.1" language="{langue}" sourcelanguage="en">']
        for contexte in dict.fromkeys(c for c, _, _ in msgs):
            x += ["<context>", f"    <name>{contexte}</name>"]
            for c, s, num in msgs:
                if c != contexte or t.get(s) is None: continue
                trad = "".join(f"<numerusform>{escape(f)}</numerusform>" for f in t[s]) if num else escape(t[s])
                x += ['    <message numerus="yes">' if num else "    <message>", f"        <source>{escape(s)}</source>",
                      f"        <translation>{trad}</translation>", "    </message>"]
            x.append("</context>")
        (ICI.parent / f"kazette_{langue}.ts").write_text("\n".join(x + ["</TS>", ""]))
    if erreurs: sys.exit(f"{erreurs} erreur(s)")
    f = RACINE / "resources/desktop/rssguard.desktop.in"
    lignes = [l for l in f.read_text().splitlines() if not l.startswith(("GenericName", "Comment"))]
    i = lignes.index("Name=@APPDATA_NAME@") + 1
    lignes[i:i] = [l for cle, s in LANCEUR.items() for l in [f"{cle}={s}"] + [f"{cle}[{g}]={v}" for k, g, v in sorted(lanceur) if k == cle]]
    f.write_text("\n".join(lignes) + "\n")
    print(len(FORMES), "catalogues écrits")

{"extraire": extraire, "produire": produire}[sys.argv[1] if len(sys.argv) > 1 else "produire"]()
