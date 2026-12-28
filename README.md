# Kazette

*A clean, modern three-column news reader for KDE Plasma, built on the RSS Guard engine.*

Lecteur de flux RSS pour KDE Plasma, avec synchronisation Nextcloud News : une interface épurée en trois colonnes et une visionneuse d'articles moderne, en Qt 6 et Kirigami.

![Kazette](docs/kazette/kazette.png)

## Fonctions

- Trois colonnes (flux, articles, lecture), qui passent à deux puis à une quand la fenêtre rétrécit.
- Lecture sans scripts ni pixels espions, texte complet récupéré sur le site, bascule vers la page web.
- Couleurs du thème Plasma, clair ou sombre.
- Tout au clavier : `J`/`K`, `Espace`, `S`, `M`… et `F1` pour la liste.
- Nextcloud News : abonnements, dossiers, lu/non lu et favoris synchronisés. Les autres services de RSS Guard restent accessibles.

## Installation

Sous Fedora et dérivées, avec `toolbox`. La compilation se fait dans un conteneur ; rien n'est ajouté au système, qui doit déjà fournir Qt 6 WebEngine et Kirigami.

```bash
git clone --recurse-submodules https://github.com/solboki/Kazette.git kazette
cd kazette
./installer.sh             # installe dans ~/.local
./installer.sh --retirer   # désinstalle, garde les données de ~/.config/kazette5
```

## Développement

- `src/rssguard/front/` : contrôleur et modèles C++ ; `src/rssguard/qml/` : interface.
- `src/librssguard*` : moteur et services de RSS Guard, à peine modifiés.
- `tests/faux-nextcloud/serveur.py` : faux serveur Nextcloud News pour les essais.

## Origine et licence

Kazette est un fork non officiel de [RSS Guard](https://github.com/martinrotter/rssguard) 5.3.1, de Martin Rotter, dont l'historique est conservé ici. Merci de ne pas lui signaler les défauts de Kazette. Licence GPL 3, voir [LICENSE.md](LICENSE.md). Icônes Breeze : KDE Visual Design Group, LGPL 3 ou ultérieure.
