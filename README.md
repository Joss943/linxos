<p align="center"><img src="docs/logo.svg" alt="Lynx OS" width="380"></p>

# Lynx OS

> **Lynx OS — branche `review` (Vague 8 validée sur `21b0f1e`, dernière préversion publiée : [`0.5.0-beta.4`](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.4) · [site officiel](https://joss943.github.io/linxos/)).** Les [quatre profils (`50632887445`)](https://github.com/Joss943/linxos/actions/runs/50632887445) et l’[installation complète avec double restauration Btrfs — disque normal et chiffré LUKS2 (`50635143430`)](https://github.com/Joss943/linxos/actions/runs/50635143430) ont passé **100 % des tests** (**9 surfaces natives C/GTK3 sans coin noir** : Menu Démarrer, Réglages rapides, Notifications + Calendrier, Snap Layouts visuels, Vue des tâches, Spotlight + aperçu, Mission Control, Launchpad / Applications & Activités, Quick Look unifié 4 interfaces et **Palette Expert native** + **12/12 correctifs d’audit**). Sauvegarde tes fichiers avant toute installation.
>
> **Anciennes installations.** Les journaux d’installation produits avec le traçage Bash actif peuvent contenir le mot de passe du compte et la phrase de chiffrement. Ne partage pas `/var/log/linxos-installation.log`. [Détails et précautions](docs/journal-installation.md).

Distribution Linux **ultra-légère**, basée sur **Debian 13 « Trixie »**, pour les vieux PC comme pour les récents.
Jeux, cybersécurité, bureautique, développement, programmes Windows.

## Télécharger

**[Télécharger l’ISO de Lynx OS 0.5.0 bêta 4](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.4/linxos-amd64.hybrid.iso)** · **[Fichier `.torrent` (avec WebSeed)](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.4/linxos-amd64.hybrid.iso.torrent)** · PC 64 bits · un seul fichier de 1,92 Gio (`2 059 567 104` octets).

Avant utilisation, compare son [empreinte SHA-256](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.4/SHA256SUMS) avec celle indiquée sur la [page de la bêta 4](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.4). Les versions précédentes ([0.5.0 bêta 3](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.3), [0.5.0 bêta 2](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.2), [0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1), [v0.4](https://github.com/Joss943/linxos/releases/tag/v0.4)) restent disponibles.

Écris-la sur une clé USB avec [Rufus](https://rufus.ie), [Balena Etcher](https://etcher.balena.io) ou GNOME Disques,
puis démarre le PC sur la clé : l'installateur Lynx s'ouvre tout de suite, sans compte ni session d'essai.
Il demande la langue, le clavier, le fuseau horaire, le disque (en effaçant tout, ou à côté de Windows
dans la place libre), l'interface (Expert, Windows 11, macOS ou Lite), puis ton nom et ton mot de passe :
ce sera le seul compte de l'ordinateur. Il copie le système de la clé, sans Internet, en quelques minutes.

## Quatre interfaces, un seul système

Au premier démarrage (et à tout moment avec « Apparence Lynx »), choisis ton interface :

| Interface | Ressemble à | Réglages propres |
|---|---|---|
| **Expert** | GNOME | barre du haut « Activités », dock, icônes Qogir Dark, 4 bureaux virtuels (Super+1…4), **palette de commandes native C/GTK3 (`linxos-pal`, Super+Maj+P, 12 Mo ouvert / 0 Kio repos, 7 catégories, badges raccourcis, calculatrice hors ligne)**, **mosaïque** des fenêtres (Super+T), **coins chauds configurables opt-in** (`linxos-coins`, 336 Kio), terminal déroulant avec **profils `dev`/`cyber` et recherche d’historique** (Super+²), **Centre Expert** (DNS, adresse MAC aléatoire, SSH, zram, swappiness, focus suit la souris…), pack d'outils Expert en option |
| **Windows 11** | Windows 11 | thème clair, sombre (fond **Dark Bloom** dédié) ou automatique, barre des tâches centrée avec filet Fluent 1 px et **boutons Réglages rapides & Notifications**, **Menu Démarrer Fluent natif C/GTK3** (`linxos-menu`, 14 Mo ouvert / 0 Kio repos, recherche + calcul en direct, Épinglé 6×3, **Récents 100 % locaux**, *Toutes les apps*, *Alimentation*, **zéro coin noir** et **zéro menu GNOME**), icônes We10X, **réglages rapides Fluent natifs C/GTK3** (tuiles 3×3 avec SSID Wi-Fi + curseurs volume & luminosité + batterie/énergie), **Centre de notifications + Calendrier Fluent natif C/GTK3 (`Win+N`)**, **Vue des tâches dédiée (`Win+Tab`)**, Snap Layouts 2 colonnes (`Win+Z`), onglets Explorateur Thunar, ancrage `Win+flèches`, bureaux virtuels (`Win+Ctrl+D/F4`), `Win+E/D/R/L/V/X/A/N/Tab`, `Alt+F4` |
| **macOS Tahoe** | macOS | apparence claire, sombre (fond **Tahoe Night** dédié) ou automatique, icônes MacTahoe, menu du logo façon menu Pomme (avec Mises à jour logicielles), barre de menus globale transparente avec ombre de lisibilité, **Spotlight natif C/GTK3 avec panneau d’aperçu en direct (`linxos-spot`, `Super+Espace`, 14 Mo ouvert / 0 Kio repos, zéro coin noir)** — résultats groupés, calcul live, pastille couleur `#hex`, icônes 64 px, miniatures/extraits de fichiers, 100 % hors ligne —, centre de contrôle **rust-glass** (`Centre de contrôle`, clair lumineux & sombre, curseurs volume/luminosité, état énergie) sur GPU Vulkan avec repli Rofi, **Mission Control** (`Ctrl+Haut`, bureaux et fenêtres ouvertes), dock verre clair/sombre intégré, onglets Fichiers Thunar, disposition `Ctrl+Cmd+flèches`, `Cmd+²` |
| **Lite** | — | Enlightenment, sans dock : pour les très vieux PC |

Partout : le **lynx** de Lynx OS (menu de démarrage, écran de chargement, connexion, fonds d'écran),
police **Inter**, icônes propres à chaque profil, effets modernes (picom) qui passent seuls en mode logiciel sur un vieux PC
(`touch ~/.config/linxos/sans-effets` pour les couper).

## Nouveautés du sprint

- **Nouveautés Vague 8 — Correctifs audit complet (`12/12 AUD`), Palette Expert native, `linxos-tumblerd` & rollback Btrfs LUKS2 (0 Kio repos, +0 octet ISO)** :
  - **Durcissement système & matériel (`AUD-01`..`AUD-12`)** : reconstruction GRUB post-rollback via `systemd-run --on-active=10s` (`LYNX_GRUB_REFAIT_OK`), support NVIDIA propriétaire KMS/GLX/GTK4, `cryptsetup` conservé hors chiffrement (clés USB LUKS), détection physique Btrfs/LUKS2 (`lsblk -srnpo`) + vérification capacité dans `linxos-cle-secours`, pare-feu `nftables` durci (`forward policy drop`, set `partage_local` RFC1918 timeout 30 min), dispatcher SSID root-only `/etc/linxos/reseau-profils.toml` + vrai SSID Wi-Fi, chiffrement OpenPGP AES-256 authentifié dans `linxos-profil-sync`, `linxos-maj` APT+Flatpak sans double instantané, miroir APT signé ArtCraft dans `depot.yml`, et **nouveau test QEMU automatisé de rollback Btrfs sur disque chiffré LUKS2 (`tests/retour-chiffre-qemu.sh`) 100 % vert**.
  - **Palette de commandes Expert native C/GTK3 (`linxos-pal`, 9ᵉ surface C/GTK3)** : **12 Mo PSS** ouvert, **0 Kio repos**, **zéro coin noir**, carte sombre `740×548`, 7 pilules de catégories (`Tab`), badges colorés, badges raccourcis clavier, calcul/conversions/UUID/mdp en direct, fermeture `Échap`, repli `--rofi`.
  - **Records RAM & démarrage (Lite intact)** : enveloppe C `linxos-tumblerd` (libère `tumblerd` après 16 s d’inactivité), `MALLOC_ARENA_MAX=1`, retrait `xfce4-notifyd` / `light-locker` / `networking.service` → **records Xvfb Windows 11 `100,3 Mio` (−21,1 %), macOS Tahoe `120,1 Mio` (−9,2 %), Lite `74,0 Mio` (−4,8 %)**, **record démarrage BIOS 1 Gio `4,413 s`** et **UEFI `4,956 s`** ; **records PSS graphique QEMU** (`222,4 Mio` UEFI 4G, `228,9 Mio` macOS LUKS2 3G).
- **Nouveautés Vague 7 — Launchpad / Applications, Activités Expert, Quick Look unifié 4 interfaces & passe RAM (0 Kio repos, +0 octet ISO)** :
  - **Launchpad / Applications macOS Tahoe & Vue Activités Expert natifs C/GTK3 (`linxos-grille`)** : **14–16 Mo PSS** ouvert, **zéro coin noir**, carte givrée Tahoe clair/sombre (titre **`Applications`** dans la barre globale) ou Qogir-Dark Expert avec **bandeau des 4 bureaux virtuels (`Alt+1..4`)**, catégories (`Toutes`, `Internet`, `Bureautique`, `Multimédia`, `Système`, `Outils`, `Tab`), calcul live et 3 rangées pleines sans coupure ; repli `--rofi` préservé et Windows 11 toujours garanti 100 % sans menu GNOME.
  - **Quick Look unifié natif C/GTK3 sur les 4 interfaces (`linxos-look` / `linxos-apercu`)** : **13–14 Mo PSS** ouvert, **zéro coin noir**, aperçu instantané hors ligne (images `GdkPixbuf` avec dimensions px, texte/code monospace, dossiers, archives `zip`/`tar`/`7z`, PDF, médias MPV, hexadécimal), titre **`Aperçu rapide`**, `Espace`/`Échap` ferme, `Entrée` ouvre.
  - **Passe RAM sans perte fonctionnelle (Lite intact)** : seuils glibc `64/32 Kio`, détournement réversible `gphoto2.monitor` sans `gphoto2` (`udisks2` et `mtp` Android intacts), `malloc_trim(0)` différé dans `linxos-moniteur` → **records Xvfb Expert 98,3 Mio, Windows 11 103,2–103,4 Mio, Lite 74,1 Mio** et **record QEMU macOS chiffré 3 Gio `515 Mio / 0 swap`** (−34 Mio vs bêta 1).
- **Nouveautés Vague 6 — Suite complète de surfaces natives C/GTK3 sans aucun coin noir (0 Kio au repos, +0 octet ISO)** :
  - **Snap Layouts visuels Windows 11 & Assistant d’ancrage natifs C/GTK3 (`linxos-snap`, `Win+Z`)** : **8 Mo PSS** ouvert, 6 schémas géométriques Fluent proportionnels cliquables (clair & sombre) + pilules rapides (Focus 74 %, Agrandir, Centrer, Grille, Colonnes, Origine) + filtre clavier + Assistant d’ancrage natif (`--choisir`), zéro coin noir, repli `--rofi`.
  - **Vue des tâches Windows 11 (`Win+Tab`) & Mission Control macOS Tahoe (`Ctrl+Haut`) natifs C/GTK3 (`linxos-vue`)** : **10–11 Mo PSS** ouverts, cartes visuelles des fenêtres avec vraies icônes d’applications, bande bureaux virtuels / Spaces interactive, titre **`Mission Control`** dans la barre globale macOS, zéro coin noir, repli `--rofi` + **Centre Expert** agrandi (`880×690`).
- **Nouveautés Vague 5 — Menus natifs C/GTK3 sans coin noir & site interactif (0 Kio au repos, +0 octet ISO)** :
  - **Menu Démarrer Windows 11 natif C/GTK3 (`linxos-menu`)** : **14 Mo PSS** ouvert (0 Kio au repos), **zéro coin noir**, recherche + calcul/conversions en direct, grille Épinglé 6×3 (libellés sur 2 lignes), section **Récents · 100 % local** (zéro pub), bascule interne *Toutes les applications* (`Alt+2`), menu *Alimentation* Fluent (`Alt+1`), repli `--rofi`.
  - **Spotlight macOS Tahoe natif C/GTK3 avec panneau d’aperçu en direct (`linxos-spot`)** : **14 Mo PSS** ouvert (0 Kio au repos), **zéro coin noir**, titre **`Spotlight`** dans la barre globale macOS, résultats groupés (`CALCUL & CONVERSION`, `APPLICATIONS`, `FICHIERS LOCAUX`, préfixes Raycast), carte calcul géante + pastille couleur `#hex` live, icône 64 px d’application, miniatures images et extraits texte de fichiers, 100 % hors ligne, repli `--rofi`.
  - **Site vitrine `web/index.html` refondu** : sélecteur interactif clair/sombre et menus natifs par interface, visionneuse plein écran, tableau complet des mesures Xvfb + QEMU et fiabilisation de `depot.yml`/`iso.yml`.
- **Nouveautés et finitions Vague 4 (0 Mo au repos)** :
  - **Centre de notifications + Calendrier Fluent natif C/GTK3 sur Windows 11 (`linxos-rapide --notifications`, `Win+N`)** : deux cartes Fluent flottantes arrondies clair et sombre (Notifications avec *Ne pas déranger* + *Tout effacer* et `GtkCalendar` interactif), **0 Kio au repos**, **12 Mo PSS** ouvert et **zéro coin noir**.
  - **Finitions visuelles & confort** : affichage du **SSID Wi-Fi** dans les réglages rapides Windows 11, filet supérieur Fluent 1 px et pilules de survol sur la barre des tâches / docks macOS & Expert (`css_panneau()`), **onglets Thunar** activés par défaut, nom **`Centre de contrôle`** et **`Son · 50%`** propres sur `rust-glass` macOS.
  - **Productivité Expert** : **coins chauds C/Xlib pur opt-in** (`linxos-coins`, 0 Kio par défaut / **341 Kio PSS** activé, ignore les jeux/vidéos plein écran) et **profils terminal `dev`/`cyber`/`--historique`**.
- **Correctifs critiques Vague 3 & outils prêts à l’emploi (0 Mo au repos)** :
  - **Windows 11 100 % sans menu GNOME** : `Super_L`/`Super_R` ouvrent uniquement le menu Démarrer, `Win+Tab` ouvre la nouvelle **Vue des tâches Windows 11** (`linxos-vue-taches`, Xlib natif sans `xdotool`), boutons **Réglages rapides** et **Notifications** ajoutés à la barre des tâches, et **fonds d’écran sombres dédiés** (*Windows 11 Dark Bloom* et *macOS Tahoe Night*) basculés automatiquement avec le thème sombre.
  - **Installateur fiabilisé** : éjection automatique du média ISO au redémarrage + arrêt garanti de la boucle installateur (`/run/linxos-installe-ok`), entrée « Démarrer Lynx OS déjà installé (disque dur) » dans le menu live et pré-application directe du profil choisi avant la première connexion.
  - **Boîte à outils complète et visible dans tous les menus (+15 lanceurs `.desktop`)** : créateur de **clé USB de secours** (`linxos-cle-secours`), **partage local de fichiers par QR code** sans cloud (`linxos-partage-local` + clic droit Thunar), **gestionnaire de démarrage** graphique (`linxos-demarrage`), profil réseau automatique par **SSID Wi-Fi** (`80-linxos-profil-ssid`), synchronisation de profil graphique (`linxos-profil-sync --gui`), guide chroot (`linxos-docteur --reparer-chroot`) et compatibilité NTFS/exFAT/MTP/GParted/polices Office (`exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `fonts-liberation`, `carlito`, `caladea`).
- **Intelligence locale hors ligne (0 Mo au repos, sans cloud ni télémétrie)** :
  - **`linxos-lanceur` & `linxos-calcul-mode` (Rust)** : classement adaptatif par fréquence d’utilisation (`liste intelligents`), fichiers récents locaux (`recents`), pourcentages naturels (`15% de 240`, `120 + 20%`), conversions de couleurs CSS (`#38a3f0 in rgb` / `hsl` / `hex`), horloges mondiales hors ligne sur 24 villes (`heure tokyo`), générateur cryptographique de mots de passe (`mdp 20`) et d’`uuid` v4 via `/dev/urandom`, décalages de dates (`+30 jours`, `semaine`), snippets TOML (`Super+Maj+K`) et 96 emojis (`Win+.`).
  - **Assistant système intelligent (`linxos-assistant`)**, **règles de placement de fenêtres (`linxos-regles-fenetres`, Xlib natif + menu interactif)** et **énergie adaptative sans démon (`85-linxos-alimentation.rules`)**.
- **Optimisation mémoire profonde, démarrage sous 5 s et ISO `zstd-19` + BitTorrent** : `linxos-notifyd` (C/Cairo, 0 Kio repos), `linxos-clipd` (C/Xlib, 333 Kio, opt-in), `dm-tool lock` sans `light-locker`, arrêt PipeWire/WirePlumber sous `lightdm`, `greeter` à tampon unique (66–67 Mio), PNG 48×48 Corbeille We10X, détournement greffons `tumblerd` et `afc.monitor`. **Démarrage UEFI ramené à `4,853 s`** (**−17,8 %** vs bêta 1), installation graphique en **91 s**, chiffrée en **65 s** ; Windows UEFI 4 Gio à **625 Mio utilisés** (`picom` actif, **−54 Mio** vs bêta 1) ; ISO mono-fichier de **1,918 Gio** (`2 059 567 104` octets) + `.torrent` et `MAGNET.txt`.
- **Socle préservé** : Brave Origin, suite ArtCraft (WordCraft, GridCraft, DeckCraft), Wine 32/64, thèmes Qogir-Dark / We10X / MacTahoe / Conflux, Lite intact, Secure Boot, NVIDIA, LUKS, Btrfs, nftables, AppArmor. [Applications](docs/applications.md) · [Outils Expert](docs/outils-expert.md) · [Réglages rapides](docs/reglages-rapides.md) · [Bilan complet](BILAN.md).

## Captures des quatre interfaces

Clique sur une capture pour l’ouvrir en pleine résolution. Les consommations à côté des noms correspondent aux sessions au repos sous Xvfb (run [`50632887445`](https://github.com/Joss943/linxos/actions/runs/50632887445)), avant l’ouverture des menus et des fenêtres.

| Expert · 99,0 Mio | Windows 11 · 100,3 Mio |
|---|---|
| [![Palette Expert native C/GTK3 (12 Mo PSS)](web/img/2c-expert-palette.png)](web/img/2c-expert-palette.png) | [![Menu Démarrer natif C/GTK3 avec Brave Origin et ArtCraft](web/img/5-windows-demarrer.png)](web/img/5-windows-demarrer.png) |
| **macOS Tahoe · 120,1 Mio** | **Lite · 74,0 Mio** |
| [![Spotlight Tahoe natif avec aperçu en direct](web/img/6b-macos-spotlight.png)](web/img/6b-macos-spotlight.png) | [![Bureau Lite avec Thunar](web/img/8-lite-fenetre.png)](web/img/8-lite-fenetre.png) |

<details>
<summary>Voir les thèmes clairs et sombres, Menu Démarrer natif, Spotlight & couleurs, Notifications + Calendrier, Vue des tâches, Mission Control, dock, palette, réglages et ArtCraft</summary>

| Menu Démarrer Windows 11 (sombre · Dark Bloom) | Spotlight Tahoe sombre (pastille couleur live `#38a3f0`) |
|---|---|
| [![Menu Démarrer Windows 11 sombre](web/img/5q-windows-demarrer-sombre.png)](web/img/5q-windows-demarrer-sombre.png) | [![Spotlight Tahoe sombre avec pastille couleur](web/img/6l-macos-spotlight-sombre.png)](web/img/6l-macos-spotlight-sombre.png) |
| **Recherche live Démarrer (`terminal`)** | **Toutes les apps (`Alt+2`) & Alimentation (`Alt+1`)** |
| [![Recherche live Menu Démarrer](web/img/5j-windows-recherche.png)](web/img/5j-windows-recherche.png) | [![Toutes les apps Windows 11](web/img/5b-windows-toutes.png)](web/img/5b-windows-toutes.png) |
| **Notifications + Calendrier Windows 11 (clair)** | **Notifications + Calendrier Windows 11 (sombre · Dark Bloom)** |
| [![Centre de notifications et Calendrier Fluent clair](web/img/5s-windows-notifications.png)](web/img/5s-windows-notifications.png) | [![Centre de notifications et Calendrier Fluent sombre](web/img/5u-windows-notifications-sombre.png)](web/img/5u-windows-notifications-sombre.png) |
| **Réglages rapides Windows 11 (clair)** | **Réglages rapides Windows 11 (sombre · Dark Bloom)** |
| [![Réglages rapides Fluent clair](web/img/5d-windows-reglages-rapides.png)](web/img/5d-windows-reglages-rapides.png) | [![Réglages rapides Fluent sombre](web/img/5r-windows-reglages-sombre.png)](web/img/5r-windows-reglages-sombre.png) |
| **Vue des tâches Windows 11 (`Win+Tab`)** | **Mission Control macOS (`Ctrl+Haut`)** |
| [![Vue des tâches Windows 11](web/img/5t-windows-vue-taches.png)](web/img/5t-windows-vue-taches.png) | [![Mission Control macOS](web/img/6k-macos-mission-control.png)](web/img/6k-macos-mission-control.png) |
| **Centre de contrôle macOS (clair)** | **Centre de contrôle macOS (sombre · Tahoe Night)** |
| [![Panneau rust-glass clair](web/img/6i-macos-verre.png)](web/img/6i-macos-verre.png) | [![Panneau rust-glass sombre](web/img/6j-macos-verre-sombre.png)](web/img/6j-macos-verre-sombre.png) |
| **Snap Layouts visuels Windows (`Win+Z` · clair)** | **Snap Layouts visuels Windows (`Win+Z` · sombre)** |
| [![Snap Layouts visuels Fluent clair](web/img/5l-windows-dispositions.png)](web/img/5l-windows-dispositions.png) | [![Snap Layouts visuels Fluent sombre](web/img/5v-windows-dispositions-sombre.png)](web/img/5v-windows-dispositions-sombre.png) |
| **Launchpad / Applications macOS (clair)** | **Launchpad / Applications macOS (sombre)** |
| [![Launchpad macOS natif clair](web/img/6m-macos-launchpad.png)](web/img/6m-macos-launchpad.png) | [![Launchpad macOS natif sombre](web/img/6n-macos-launchpad-sombre.png)](web/img/6n-macos-launchpad-sombre.png) |
| **Quick Look unifié — Texte (Expert)** | **Quick Look unifié — Image (macOS)** |
| [![Quick Look texte natif](web/img/2g-apercu-rapide.png)](web/img/2g-apercu-rapide.png) | [![Quick Look image natif macOS](web/img/6o-macos-apercu-image.png)](web/img/6o-macos-apercu-image.png) |
| **Centre Expert** | **Spotlight** |
| [![Centre Expert](web/img/2d-centre-expert.png)](web/img/2d-centre-expert.png) | [![Spotlight](web/img/6b-macos-spotlight.png)](web/img/6b-macos-spotlight.png) |

| WordCraft | GridCraft | DeckCraft |
|---|---|---|
| [![Texte](web/img/wordcraft.png)](web/img/wordcraft.png) | [![Tableur](web/img/gridcraft.png)](web/img/gridcraft.png) | [![Présentations](web/img/deckcraft.png)](web/img/deckcraft.png) |

| Dock Expert | Palette de commandes |
|---|---|
| [![Bureau Expert avec le dock](web/img/1-expert.png)](web/img/1-expert.png) | [![Palette Expert avec les icônes Qogir-Dark](web/img/2c-expert-palette.png)](web/img/2c-expert-palette.png) |

| Windows · We10X | Windows · We10X sombre |
|---|---|
| [![Explorateur clair](web/img/5f-windows-explorateur.png)](web/img/5f-windows-explorateur.png) | [![Explorateur sombre](web/img/5p-windows-sombre.png)](web/img/5p-windows-sombre.png) |
| **macOS · MacTahoe** | **macOS · MacTahoe sombre** |
| [![Fichiers en clair](web/img/6a-macos-fichiers.png)](web/img/6a-macos-fichiers.png) | [![Fichiers en sombre](web/img/6g-macos-sombre.png)](web/img/6g-macos-sombre.png) |

[Voir la mosaïque Expert](web/img/2b-expert-mosaique.png)

</details>

## Mémoire au repos

La somme des PSS attribue à chaque processus sa part des pages partagées. L’[aperçu des quatre profils (`50632887445`)](https://github.com/Joss943/linxos/actions/runs/50632887445) utilise un écran virtuel Xvfb et arrondit après addition. Les mesures de la machine entière dans QEMU figurent dans [l’audit](AUDIT.md).

| Interface | 0.5.0-beta.1 | Actuel (session seule) | Avec Xvfb | Écart |
|---|---:|---:|---:|---:|
| Expert | 103,6 Mio | **99,0 Mio** *(record 98,3 V7)* | 188,4 Mio | −4,6 Mio (−4,4 %) |
| Windows 11 | 127,2 Mio | **100,3 Mio** *(record, `linxos-tumblerd`)* | 190,4 Mio | **−26,9 Mio (−21,1 %)** |
| macOS Tahoe | 132,2 Mio | **120,1 Mio** *(record)* | 210,0 Mio | **−12,1 Mio (−9,2 %)** |
| Lite | 77,7 Mio | **74,0 Mio** *(record)* | 141,1 Mio | **−3,7 Mio (−4,8 %)** |

### RAM du système installé

Dans [QEMU (`50635143430` sur `21b0f1e`, ISO `50632868041`)](https://github.com/Joss943/linxos/actions/runs/50635143430), `free -m` mesure la mémoire utilisée par toute la machine virtuelle. Ces essais sont indépendants des mesures sous Xvfb.

| Profil et configuration | Écran de connexion | Session ouverte | PSS graphique | Échange utilisé | Démarrage |
|---|---:|---:|---:|---:|---:|
| [Windows 11, UEFI, 4 Gio](docs/captures/gui-uefi-session.png) *(picom actif)* | **549 Mio** | **637 Mio** *(619 sur `50628397814`)* | **222,4 Mio** *(record)* | **0 Mio** | **4,956 s** *(record **4,853 s**)* |
| [macOS, disque chiffré, 3 Gio](docs/captures/chiffre-3-session-macos.png) | **456 Mio** | **527 Mio** *(record 515 V7)* | **228,9 Mio** *(record)* | **0 Mio** | 42,668 s *(userspace **2,922 s**)* |
| [Windows 11, BIOS, 1 Gio](docs/captures/gui-bios1g-session.png) *(picom actif)* | **341 Mio** | **429 Mio** *(record 408 V8a)* | **222,9 Mio** (`228 242 Kio`) | **0 Mio** *(−23)* | **4,413 s** *(record absolu)* |
| Windows 11, BIOS, 384 Mio | **161 Mio** | **210 Mio** *(sur `50628397814`)* | 127,2 Mio (connexion) | 18 Mio (connexion) | **4,864 s** *(record **4,777 s**)* |

À 384 Mio, la connexion démarre mais l’ouverture de session dépend de la charge ; cette configuration demeure un test de limite déconseillé. Les mesures globales d’Expert et de Lite dans QEMU restent à effectuer.

## Image d’installation

Sur les [essais QEMU de la vague 8 (`50635143430`)](BILAN.md) (ISO [`50632868041`](https://github.com/Joss943/linxos/actions/runs/50632868041), commit `21b0f1e`, **`2 059 567 104` octets / 1,918 Gio**), l’installation graphique passe de **197 s (v0.4) / 121 s (bêta 1) à 92 s**, et l’installation chiffrée de **179 s / 93 s à 56 s**. La purge de l’installateur (`cryptsetup` conservé hors chiffrement), la pré-application de Windows 11, la **double restauration Btrfs (disque normal + chiffré LUKS2 avec reconstruction GRUB `systemd-run`)**, le pare-feu `nftables` (`input`/`forward` `policy drop`), AppArmor, tous les tests `tests/diagnostic.sh` et les contrôles du journal privé ont réussi.

L’ISO mono-fichier `zstd` niveau 19 de la vague 8 (`21b0f1e`) mesure **2 059 567 104 octets** (1,918 Gio, SHA-256 `b48e1329cc964979fcb16e048dc7fd5e3eac78324862329542de0a5191638a8e`), accompagnée d’un fichier `.torrent` (`btih=35c4238578ba86d5a6950cfb344b822e410f11c9`) et de `MAGNET.txt` (plafond technique porté à 4 Gio pour l’évolution future). Le bureau utilise zram avec zstd et démarre les services d’impression à la demande.

## Compatibilité

- **Vieux et nouveaux PC** : BIOS et UEFI, tous les firmwares Debian, Intel, AMD et NVIDIA (pilote libre), processeurs 64 bits
- **Secure Boot** : démarre avec shim et le noyau signés Debian
- **NVIDIA** : au premier démarrage, Lynx détecte la carte et propose le pilote officiel,
  avec l'enrôlement de la clé Secure Boot (MOK). Également dans le menu : « Pilote NVIDIA »
- **Programmes Windows** : Wine 32 et 64 bits intégré, double-clic sur un `.exe` ou un `.msi`.
  Bottles est proposé en option pour les jeux.

## Sécurité

Pare-feu actif (nftables : refus par défaut avec exceptions pour le fonctionnement du réseau), AppArmor, noyau durci
(sysctl), mises à jour de sécurité automatiques (sur secteur uniquement, sans redémarrage forcé),
DNS chiffré quand c'est possible (DNS sur TLS, Quad9), Snap bloqué.

## Instantanés et retour arrière

Lynx OS s'installe en **btrfs** : le système est photographié avant chaque mise à jour, chaque jour,
et à l'installation (état d'origine). Si une mise à jour casse quelque chose, le menu de démarrage
propose « Instantanés de Lynx OS » (et s'affiche de lui-même après deux démarrages ratés) ;
« Restauration du système » rend l'état choisi définitif. Les fichiers personnels ne sont jamais
touchés. Aussi : **Diagnostic du système** (`linxos-docteur`, correctifs sûrs), **Nettoyage**,
vérification mensuelle du disque, **partage de connexion** avec QR code, éclairage nocturne automatique.

## Diagnostic hors ligne

Pour vérifier l’état du PC sans connexion, lance `linxos-docteur --etat`. Pour créer un rapport privé, utilise `linxos-docteur --export "$HOME/lynx-etat.txt"`. Les options `--historique` et `--ports` affichent les derniers changements de paquets et les services en écoute. Ces deux listes restent hors du rapport.

Consulter le [guide du Docteur](docs/diagnostic.md) et le [scénario de panne et restauration](docs/restauration-qemu.md).

## Langues et claviers

Le menu de démarrage de la clé USB propose 22 langues et 23 dispositions de clavier (AZERTY, QWERTY,
QWERTZ, BÉPO…), choisies séparément.

## Applications

Les quatre interfaces de [l’ISO de développement](docs/applications.md) utilisent **Brave Origin** et les applications natives
**ArtCraft** pour les documents (WordCraft), les feuilles de calcul (GridCraft)
et les présentations (DeckCraft). Elles incluent aussi Thunar, un terminal, un éditeur,
des visionneuses, mpv et les outils Rust ripgrep, fd, bat et eza.

**Au choix au premier démarrage** (« Applications Lynx ») : Firefox, Chromium, Steam, Lutris, Heroic,
LibreOffice, OnlyOffice, Thunderbird, VLC, GIMP, Kdenlive, OBS, Discord, VS Code, Wireshark, Bottles.

**Outils Expert** (proposés en choisissant l'interface Expert, ou menu « Outils Expert ») :
- cybersécurité : nmap, tshark, tcpdump, hashcat, john, hydra, sqlmap, gobuster, ffuf, aircrack-ng, binwalk
- développement : gcc, cmake, gdb, Python, Node.js, Git, Neovim
- bases de données : clients SQLite, PostgreSQL, MariaDB
- virtualisation : QEMU + quickemu, podman, distrobox

Cyber complet : `linxos-kali` ouvre un Kali Linux en conteneur (Metasploit…).

## Mises à jour : le dépôt Lynx

Les fichiers propres à Lynx OS sont livrés sous forme de paquets Debian, publiés sur
**https://joss943.github.io/linxos/** et signés avec la clé du dépôt :

| Paquet | Contenu |
|---|---|
| `linxos-base` | réglages RAM, sécurité (pare-feu, noyau), allègement d'APT et dpkg, nom Lynx OS, source des mises à jour |
| `linxos-desktop` | les quatre interfaces, « Apparence Lynx », logo, effets, écran de connexion |
| `linxos-tools` | `linxos-exe` (Rust), Applications Lynx, assistant NVIDIA, `linxos-kali` |
| `linxos-interfaces` | thèmes des quatre interfaces (Orchis, Fluent, MacTahoe, Qogir, We10X, Conflux, Colloid) |
| `linxos-expert` | outils Expert (installé à la demande) |

Chaque modification de `paquets/` ou `rust/` envoyée sur `main` est construite, testée
(installation et désinstallation) puis publiée par GitHub Actions. Les PC sous Lynx la reçoivent
avec les mises à jour habituelles (`sudo apt update && sudo apt upgrade`).

Première mise en service (une seule fois) : `paquets/creer-cle.sh` crée la clé de signature.

## Outils Lynx en Rust

- `linxos-exe` : lance les programmes Windows. Lit l'en-tête PE (32 ou 64 bits), prépare Wine,
  puis se remplace par Wine : aucun processus ne reste en mémoire. Binaire de 400 Ko, sans dépendance.

Source : `rust/linxos-exe/`. Compilé dans le paquet `linxos-tools`.

## Construire l'ISO

**Dans le cloud (recommandé)** : onglet *Actions* du dépôt → « Construire l'ISO » → *Run workflow*.
L'ISO apparaît en artefact au bout de 30 à 40 minutes. Pousser un tag `vX.Y` la publie en Release.

**Sur ton PC** (il faut podman et sudo) :

```bash
./build-iso.sh
```

## Organisation

- `auto/config` : options de la distribution (Debian 13, Secure Boot, firmwares, démarrage)
- `config/package-lists/` : paquets, classés par thème
- `paquets/` : les paquets Lynx (`linxos-*`) et leurs scripts (`themes.sh` compile les thèmes)
- `rust/` : outils Lynx écrits en Rust
- `config/hooks/normal/0500-linxos.hook.chroot` : Wine, réglages de l'image, allègement
- `.github/workflows/` : compilation de l'ISO et publication du dépôt dans le cloud

Les noms techniques (`linxos-*`, dépôt `Joss943/linxos`) gardent l'ancienne orthographe pour que
les PC déjà installés continuent de recevoir les mises à jour.

## Licence

Lynx OS est distribué sous licence **GNU GPL v3.0 ou ultérieure** : voir [LICENSE](LICENSE).
Les logiciels inclus (Debian, Xfce, Enlightenment, Orchis, Fluent, MacTahoe, Qogir, We10X, Conflux, Colloid, Inter, picom, Wine…) gardent leur propre licence.
