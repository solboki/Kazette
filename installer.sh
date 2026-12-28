#!/bin/bash
# Compile puis installe Kazette pour le compte courant (sans sudo).
# Désinstaller : ./installer.sh --retirer   (les données de ~/.config/kazette5 sont gardées)
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
OPT="$HOME/.local/opt/kazette"; BIN="$HOME/.local/bin/kazette"; PARTAGE="$HOME/.local/share"; ID=local.kazette
LANCEUR="$PARTAGE/applications/$ID.desktop"
ICONE="$PARTAGE/icons/hicolor/scalable/apps/$ID.svg"; ICONE_PNG="$PARTAGE/icons/hicolor/512x512/apps/$ID.png"
ICONE_MONO="$PARTAGE/icons/hicolor/symbolic/apps/$ID-symbolic.svg"
if [ "${1:-}" = "--retirer" ]; then
  rm -rf "$OPT"; rm -f "$BIN" "$LANCEUR" "$ICONE" "$ICONE_PNG" "$ICONE_MONO"
  echo "Kazette est retirée."; exit 0
fi
TESTS=OFF ./build.sh
# Installe à côté puis échange, pour ne jamais laisser une version à moitié copiée.
rm -rf "$OPT.neuf"; mkdir -p "$(dirname "$OPT")" "$(dirname "$BIN")"
toolbox run -c kazette-build cmake --install build --prefix "$OPT.neuf" >/dev/null
rm -rf "$OPT.neuf/include"
rm -rf "$OPT"; mv "$OPT.neuf" "$OPT"
ln -sfn "$OPT/bin/kazette" "$BIN"
install -Dm644 "$OPT/share/applications/$ID.desktop" "$LANCEUR"
sed -i "s#^Exec=kazette#Exec=$OPT/bin/kazette#" "$LANCEUR"
install -Dm644 resources/graphics/kazette.svg "$ICONE"
install -Dm644 resources/graphics/kazette.png "$ICONE_PNG"
install -Dm644 resources/graphics/kazette-symbolic.svg "$ICONE_MONO"
desktop-file-validate "$LANCEUR" || true
update-desktop-database "$PARTAGE/applications" 2>/dev/null || true
kbuildsycoca6 >/dev/null 2>&1 || true
echo "Kazette est installée : $LANCEUR"
