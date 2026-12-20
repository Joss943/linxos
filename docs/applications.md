# Applications de l’ISO amd64

Les profils Expert, Windows 11, macOS et Lite partagent les mêmes choix à la première connexion. Les préférences personnelles déjà enregistrées ont priorité. Les applications sont dans l’image et ne demandent aucun téléchargement pendant l’installation.

| Usage | Application | Formats associés |
|---|---|---|
| Web | [Brave Origin](https://brave.com/origin/linux/) | HTTP, HTTPS, HTML, XHTML |
| Texte | [WordCraft](https://github.com/storytold/wordcraft/releases/tag/v0.21.0) | DOCX, DOC, ODT, RTF |
| Tableur | [GridCraft](https://github.com/storytold/gridcraft/releases/tag/v0.20.0) | XLSX, ODS, CSV, TSV |
| Présentations | [DeckCraft](https://github.com/storytold/deckcraft/releases/tag/v0.20.0) | PPTX, PPT, PPSX, POTX |

Ces associations reprennent les formats déclarés par les logiciels. Elles ne garantissent pas la fidélité des macros ou de la mise en page. Les applications [ArtCraft](https://getartcraft.dev/apps) sont encore en développement. Conserver les originaux des documents importants. Mousepad reste disponible pour les fichiers texte simples et Atril pour les PDF.

## Vérifier et changer une association

Exécuter `gio mime x-scheme-handler/https` ou `gio mime application/vnd.openxmlformats-officedocument.presentationml.presentation`. Dans Thunar, utiliser **Ouvrir avec** pour choisir un autre logiciel et le mémoriser. Pour rétablir le navigateur, choisir Brave Origin dans les applications préférées de Xfce. Un réglage personnel peut prendre le pas sur les valeurs de `/etc/xdg/linxos/mimeapps.list`.

## Construction et mises à jour

Le script [paquets/applications.sh](../paquets/applications.sh) fixe les versions et les empreintes SHA-256 des trois applications natives ArtCraft (licences MIT / Apache-2.0), de Brave Origin et du trousseau Brave. Une erreur de téléchargement ou de somme arrête la construction.

- **Brave Origin** est maintenu à jour par son dépôt APT officiel (`/etc/apt/sources.list.d/brave-browser-release.sources`), signé par sa clé dédiée.
- **WordCraft, GridCraft et DeckCraft** sont désormais également récupérés avec contrôle SHA-256 (`paquets/applications.sh --artcraft`) et publiés dans le **dépôt APT signé de Lynx OS** (`https://joss943.github.io/linxos/`) par le workflow `depot.yml`, permettant leur mise à jour automatique via `apt` et `linxos-maj` sur les ordinateurs déjà installés.

La configuration dpkg exclut les trois exécutables supplémentaires `*-cli` sur l’ISO et lors des mises à jour APT. Pour utiliser ces outils en ligne de commande, retirer les trois règles ArtCraft de `/etc/dpkg/dpkg.cfg.d/01-linxos-leger` et réinstaller les paquets concernés. Sur une installation Debian utilisant uniquement le dépôt Lynx, ces applications restent suggérées et installables via `apt install wordcraft gridcraft deckcraft`.
