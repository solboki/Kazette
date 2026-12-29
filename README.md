# Kazette

*A clean, modern three-column news reader for KDE Plasma, built on the RSS Guard engine.*

Lecteur de flux RSS pour KDE Plasma, avec synchronisation Nextcloud News : une interface épurée en trois colonnes et une visionneuse d'articles moderne, en Qt 6 et Kirigami.

![Kazette](docs/kazette/kazette.png)

## Fonctions

- Trois colonnes (flux, articles, lecture), qui passent à deux puis à une quand la fenêtre rétrécit.
- Lecture sans scripts ni pixels espions, texte complet récupéré sur le site, bascule vers la page web.
- Sites avec abonnement : on se connecte une fois (cadenas), puis les articles s'affichent en entier. Seule la session est gardée, jamais le mot de passe.
- Glisser-déposer des flux : dans un dossier, hors d'un dossier, ou sur un autre flux pour créer un dossier (Nextcloud News et comptes locaux), avec annulation.
- Texte complet débarrassé des publicités, encarts de partenaires et rubriques du site.
- Couleurs du thème Plasma, clair ou sombre.
- Tout au clavier : `J`/`K`, `Espace`, `S`, `M`… et `F1` pour la liste.
- Flux et dossiers avec du nouveau mis en relief, avec leur nombre d'articles non lus.
- Tous les services de RSS Guard : flux locaux sans compte, Nextcloud News, Google Reader API (FreshRSS, Miniflux, Inoreader, The Old Reader, BazQux, Reedah…), Tiny Tiny RSS, Feedly, Gmail, Google Agenda et XMPP.
- Pages « Découvrir » : près de 700 flux proposés par centres d'intérêt et par langue, abonnement en un clic.
- Notifications du bureau et son au choix pour les nouveaux articles ; icône monochrome, blanche ou noire, dans la zone de notification tant qu'il y a des non-lus (réglable).
- Interface en 23 langues, celles de RSS Guard : langue du système par défaut, modifiable dans les réglages.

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
- `localization/kazette/` : traductions de l'interface, un fichier JSON par langue. Les textes du code sont en anglais ; `catalogues.py extraire` relève les nouveaux, `catalogues.py produire` contrôle et écrit les catalogues. Les premières traductions sont automatiques : corrections bienvenues.
- `src/rssguard/discover/` : flux proposés dans « Découvrir » (`feeds.json`) ; `check.py` vérifie qu'ils répondent et publient encore.
- `tests/faux-nextcloud/serveur.py` : faux serveur Nextcloud News pour les essais.

## Auteur

Kazette est développé par **Boris Solodki** ([solboki@solodki.fr](mailto:solboki@solodki.fr)).

**Développé avec l'aide d'un grand modèle de langage (LLM)** : Claude Opus 5.6 (`claude-opus-5-6`) d'Anthropic, utilisé dans Claude Code 2.1.358. Il a servi à écrire l'interface, à adapter le moteur, à traduire les textes et à réunir les flux proposés.

## Origine et licence

Kazette est un fork non officiel de [RSS Guard](https://github.com/martinrotter/rssguard) 5.3.1, de Martin Rotter, dont l'historique est conservé ici. Merci de ne pas lui signaler les défauts de Kazette. Licence GPL 3, voir [LICENSE.md](LICENSE.md). Icônes Breeze : KDE Visual Design Group, LGPL 3 ou ultérieure.
