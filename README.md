<p align="center"><img src="docs/logo.svg" alt="Lynx OS" width="380"></p>

# Lynx OS

> **Lynx OS — branche de développement `review` (Vague 3, commit `f29fc63`, dernière préversion publiée : `0.5.0-beta.2`).** Les [quatre profils](https://github.com/Joss943/linxos/actions/runs/50493543224) et l’[installation complète avec restauration Btrfs et chiffrement](https://github.com/Joss943/linxos/actions/runs/50495941978) ont passé 100 % des tests. Sauvegarde tes fichiers avant toute installation.
>
> **Anciennes installations.** Les journaux d’installation produits avec le traçage Bash actif peuvent contenir le mot de passe du compte et la phrase de chiffrement. Ne partage pas `/var/log/linxos-installation.log`. [Détails et précautions](docs/journal-installation.md).

Distribution Linux **ultra-légère**, basée sur **Debian 13 « Trixie »**, pour les vieux PC comme pour les récents.
Jeux, cybersécurité, bureautique, développement, programmes Windows.

## Télécharger

**[Télécharger l’ISO de Lynx OS 0.5.0 bêta 2](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.2/linxos-amd64.hybrid.iso)** · **[Fichier `.torrent` (avec WebSeed)](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.2/linxos-amd64.hybrid.iso.torrent)** · PC 64 bits · un seul fichier de 1,91 Gio (`2 055 536 640` octets).

Avant utilisation, compare son [empreinte SHA-256](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.2/SHA256SUMS) avec celle indiquée sur la [page de la bêta 2](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.2). Les versions précédentes ([0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1), [v0.4](https://github.com/Joss943/linxos/releases/tag/v0.4)) restent disponibles.

Écris-la sur une clé USB avec [Rufus](https://rufus.ie), [Balena Etcher](https://etcher.balena.io) ou GNOME Disques,
puis démarre le PC sur la clé : l'installateur Lynx s'ouvre tout de suite, sans compte ni session d'essai.
Il demande la langue, le clavier, le fuseau horaire, le disque (en effaçant tout, ou à côté de Windows
dans la place libre), l'interface (Expert, Windows 11, macOS ou Lite), puis ton nom et ton mot de passe :
ce sera le seul compte de l'ordinateur. Il copie le système de la clé, sans Internet, en quelques minutes.

## Quatre interfaces, un seul système

Au premier démarrage (et à tout moment avec « Apparence Lynx »), choisis ton interface :

| Interface | Ressemble à | Réglages propres |
|---|---|---|
| **Expert** | GNOME | barre du haut « Activités », dock, icônes Qogir Dark, 4 bureaux virtuels (Super+1…4), **palette de commandes** (Super+Maj+P, calculatrice hors ligne), **mosaïque** des fenêtres (Super+T), terminal déroulant (Super+²), **Centre Expert** (DNS, adresse MAC aléatoire, SSH, zram, swappiness, focus suit la souris…), pack d'outils Expert en option |
| **Windows 11** | Windows 11 | thème clair, sombre (fond **Dark Bloom** dédié) ou automatique, barre des tâches centrée avec **boutons Réglages rapides & Notifications**, menu Démarrer en grille (avec onglet Récents local, calculs directs et **zéro menu GNOME**), icônes We10X, **réglages rapides Fluent natifs C/GTK3** (tuiles 3×3 + curseurs volume & luminosité + batterie/énergie), **Vue des tâches dédiée (`Win+Tab`)**, Snap Layouts 2 colonnes (`Win+Z`), ancrage `Win+flèches`, bureaux virtuels (`Win+Ctrl+D/F4`), Centre de notifications (`Win+N`), `Win+E/D/R/L/V/X/A/Tab`, `Alt+F4` |
| **macOS Tahoe** | macOS | apparence claire, sombre (fond **Tahoe Night** dédié) ou automatique, icônes MacTahoe, menu du logo façon menu Pomme (avec Mises à jour logicielles), barre de menus globale transparente, **Spotlight intelligent hors ligne** (`Super+Espace`, classement adaptatif par fréquence, fichiers récents `Alt+3`, calculs, pourcentages, couleurs, fuseaux, mots de passe, UUID), centre de contrôle **rust-glass** (clair lumineux & sombre, curseurs volume/luminosité, état énergie) sur GPU Vulkan avec repli Rofi, **Mission Control** (`Ctrl+Haut`, bureaux et fenêtres ouvertes), dock verre clair/sombre intégré, disposition `Ctrl+Cmd+flèches`, `Cmd+²` |
| **Lite** | — | Enlightenment, sans dock : pour les très vieux PC |

Partout : le **lynx** de Lynx OS (menu de démarrage, écran de chargement, connexion, fonds d'écran),
police **Inter**, icônes propres à chaque profil, effets modernes (picom) qui passent seuls en mode logiciel sur un vieux PC
(`touch ~/.config/linxos/sans-effets` pour les couper).

## Nouveautés du sprint

- **Correctifs critiques Vague 3 & outils prêts à l’emploi (0 Mo au repos)** :
  - **Windows 11 100 % sans menu GNOME** : `Super_L`/`Super_R` ouvrent uniquement le menu Démarrer, `Win+Tab` ouvre la nouvelle **Vue des tâches Windows 11** (`linxos-vue-taches`, Xlib natif sans `xdotool`), boutons **Réglages rapides** et **Notifications** ajoutés à la barre des tâches, et **fonds d’écran sombres dédiés** (*Windows 11 Dark Bloom* et *macOS Tahoe Night*) basculés automatiquement avec le thème sombre.
  - **Installateur fiabilisé** : éjection automatique du média ISO au redémarrage + arrêt garanti de la boucle installateur (`/run/linxos-installe-ok`), entrée « Démarrer Lynx OS déjà installé (disque dur) » dans le menu live et pré-application directe du profil choisi avant la première connexion.
  - **Boîte à outils complète et visible dans tous les menus (+15 lanceurs `.desktop`)** : créateur de **clé USB de secours** (`linxos-cle-secours`), **partage local de fichiers par QR code** sans cloud (`linxos-partage-local` + clic droit Thunar), **gestionnaire de démarrage** graphique (`linxos-demarrage`), profil réseau automatique par **SSID Wi-Fi** (`80-linxos-profil-ssid`), synchronisation de profil graphique (`linxos-profil-sync --gui`), guide chroot (`linxos-docteur --reparer-chroot`) et compatibilité NTFS/exFAT/MTP/GParted/polices Office (`exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `fonts-liberation`, `carlito`, `caladea`).
- **Intelligence locale hors ligne (0 Mo au repos, sans cloud ni télémétrie)** :
  - **`linxos-lanceur` & `linxos-calcul-mode` (Rust)** : classement adaptatif par fréquence d’utilisation (`liste intelligents`), fichiers récents locaux (`recents`), pourcentages naturels (`15% de 240`, `120 + 20%`), conversions de couleurs CSS (`#38a3f0 in rgb` / `hsl` / `hex`), horloges mondiales hors ligne sur 24 villes (`heure tokyo`), générateur cryptographique de mots de passe (`mdp 20`) et d’`uuid` v4 via `/dev/urandom`, décalages de dates (`+30 jours`, `semaine`), snippets TOML (`Super+Maj+K`) et 96 emojis (`Win+.`).
  - **Assistant système intelligent (`linxos-assistant`)**, **règles de placement de fenêtres (`linxos-regles-fenetres`, Xlib natif + menu interactif)** et **énergie adaptative sans démon (`85-linxos-alimentation.rules`)**.
- **Fidélité visuelle Windows 11 et macOS Tahoe** :
  - **Windows 11** : panneau de **réglages rapides Fluent natif en C / GTK3 (`linxos-rapide`, `Win+A`)** — 0 Kio au repos, **12 Mo PSS** ouvert, grille 3×3 clair/sombre, curseurs volume (`wpctl`) et luminosité, barre batterie/énergie ; menu Démarrer (`676 px`) avec vue **Récents ›** locale (`Alt+3`, zéro pub) ; Snap Layouts `Win+Z` en grille 2 colonnes ; Centre de notifications (`Win+N`) et mode sombre intégral avec fond Dark Bloom.
  - **macOS Tahoe** : panneau **`rust-glass` 0.4.0** clair lumineux + sombre, barre supérieure transparente + dock Liquid Glass clair/sombre, fond nocturne Tahoe Night, Spotlight adaptatif avec fichiers récents (`Alt+3`), **Mission Control** (`Ctrl+Haut`, bureaux `1/N` et fenêtres ouvertes en Xlib natif), et entrée *Mises à jour logicielles…* dans le menu logo.
- **Optimisation mémoire profonde, démarrage et ISO `zstd-19` + BitTorrent** : `linxos-notifyd` (C/Cairo, 0 Kio repos), `linxos-clipd` (C/Xlib, 325 Kio, opt-in), `dm-tool lock` sans `light-locker`, arrêt PipeWire/WirePlumber sous `lightdm`, `greeter` à tampon unique (66–67 Mio), PNG 48×48 Corbeille We10X, détournement greffons `tumblerd` et `afc.monitor`. Démarrage UEFI ramené à **`5,088 s`** (−13,9 % vs bêta 1), installation graphique en **92 s**, chiffrée en **56 s** (−39,8 %) ; ISO mono-fichier de **1,918 Gio** (`2 059 567 104` octets) + `.torrent` et `MAGNET.txt`.
- **Socle préservé** : Brave Origin, suite ArtCraft (WordCraft, GridCraft, DeckCraft), Wine 32/64, thèmes Qogir-Dark / We10X / MacTahoe / Conflux, Lite intact, Secure Boot, NVIDIA, LUKS, Btrfs, nftables, AppArmor. [Applications](docs/applications.md) · [Outils Expert](docs/outils-expert.md) · [Réglages rapides](docs/reglages-rapides.md) · [Bilan complet](BILAN.md).

## Captures des quatre interfaces

Clique sur une capture pour l’ouvrir en pleine résolution. Les consommations à côté des noms correspondent aux sessions au repos sous Xvfb (run [`50493543224`](https://github.com/Joss943/linxos/actions/runs/50493543224)), avant l’ouverture des menus et des fenêtres.

| Expert · 99,6 Mio | Windows 11 · 104,5 Mio |
|---|---|
| [![Activités et recherche](web/img/2-expert-activites.png)](web/img/2-expert-activites.png) | [![Menu Démarrer avec Brave Origin et ArtCraft](web/img/5-windows-demarrer.png)](web/img/5-windows-demarrer.png) |
| **macOS Tahoe · 120,5 Mio** | **Lite · 74,4 Mio** |
| [![Bureau macOS et dock](web/img/6-macos.png)](web/img/6-macos.png) | [![Bureau Lite avec Thunar](web/img/8-lite-fenetre.png)](web/img/8-lite-fenetre.png) |

<details>
<summary>Voir les thèmes clairs et sombres, Vue des tâches, Mission Control, dock, palette, réglages et ArtCraft</summary>

| Réglages rapides Windows 11 (clair) | Réglages rapides Windows 11 (sombre · Dark Bloom) |
|---|---|
| [![Réglages rapides Fluent clair](web/img/5d-windows-reglages-rapides.png)](web/img/5d-windows-reglages-rapides.png) | [![Réglages rapides Fluent sombre](web/img/5r-windows-reglages-sombre.png)](web/img/5r-windows-reglages-sombre.png) |
| **Vue des tâches Windows 11 (`Win+Tab`)** | **Mission Control macOS (`Ctrl+Haut`)** |
| [![Vue des tâches Windows 11](web/img/5t-windows-vue-taches.png)](web/img/5t-windows-vue-taches.png) | [![Mission Control macOS](web/img/6k-macos-mission-control.png)](web/img/6k-macos-mission-control.png) |
| **Centre de contrôle macOS (clair)** | **Centre de contrôle macOS (sombre · Tahoe Night)** |
| [![Panneau rust-glass clair](web/img/6i-macos-verre.png)](web/img/6i-macos-verre.png) | [![Panneau rust-glass sombre](web/img/6j-macos-verre-sombre.png)](web/img/6j-macos-verre-sombre.png) |
| **Snap Layouts Windows (`Win+Z`)** | **Menu logo macOS & Spotlight** |
| [![Snap Layouts Fluent 2 colonnes](web/img/5l-windows-dispositions.png)](web/img/5l-windows-dispositions.png) | [![Menu logo macOS avec Mises à jour](web/img/6c-macos-menu-logo.png)](web/img/6c-macos-menu-logo.png) |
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

La somme des PSS attribue à chaque processus sa part des pages partagées. L’[aperçu des quatre profils (`50493543224`)](https://github.com/Joss943/linxos/actions/runs/50493543224) utilise un écran virtuel Xvfb et arrondit après addition. Les mesures de la machine entière dans QEMU figurent dans [l’audit](AUDIT.md).

| Interface | 0.5.0-beta.1 | Actuel (session seule) | Avec Xvfb | Écart |
|---|---:|---:|---:|---:|
| Expert | 103,6 Mio | **99,6 Mio** | 190,9 Mio | −4,0 Mio (−3,9 %) |
| Windows 11 | 127,2 Mio | **104,5 Mio** | 196,0 Mio | −22,7 Mio (−17,8 %) |
| macOS Tahoe | 132,2 Mio | **120,5 Mio** | 211,9 Mio | −11,7 Mio (−8,9 %) |
| Lite | 77,7 Mio | **74,4 Mio** | 141,1 Mio | −3,3 Mio (−4,2 %) |

### RAM du système installé

Dans [QEMU (`50495941978`)](https://github.com/Joss943/linxos/actions/runs/50495941978), `free -m` mesure la mémoire utilisée par toute la machine virtuelle. Ces essais sont indépendants des mesures sous Xvfb.

| Profil et configuration | Écran de connexion | Session ouverte | PSS graphique | Échange utilisé | Démarrage |
|---|---:|---:|---:|---:|---:|
| [Windows 11, UEFI, 4 Gio](docs/captures/gui-uefi-session.png) *(picom actif)* | **529 Mio** | **633 Mio** *(−46)* | **225,0 Mio** (`230 422 Kio`) | 0 Mio | **5,088 s** *(−13,9 %)* |
| [macOS, disque chiffré, 3 Gio](docs/captures/chiffre-3-session-macos.png) | **490 Mio** | **531 Mio** *(−18)* | **229,4 Mio** (`234 876 Kio`) | 0 Mio | 42,697 s *(saisie incluse)* |
| [Windows 11, BIOS, 1 Gio](docs/captures/gui-bios1g-session.png) *(picom actif)* | **337 Mio** | **423 Mio** | **226,6 Mio** (`232 009 Kio`) | **0 Mio** *(−23)* | **5,086 s** |
| Windows 11, BIOS, 384 Mio | **166 Mio** | — *(non confirmée)* | — | 17 Mio (connexion) | **4,927 s** |

À 384 Mio, la connexion démarre mais l’ouverture de session reste aléatoire selon les essais ; cette configuration demeure déconseillée. Les mesures globales d’Expert et de Lite dans QEMU restent à effectuer.

## Image d’installation

Sur les [essais QEMU de la vague 3 (`50495941978`)](BILAN.md) (ISO [`50493562206`](https://github.com/Joss943/linxos/actions/runs/50493562206), commit `f29fc63`, **`2 059 567 104` octets / 1,918 Gio**), l’installation graphique passe de **197 s (v0.4) / 121 s (bêta 1) à 92 s**, et l’installation chiffrée de **179 s / 93 s à 56 s**. La purge de l’installateur, la pré-application de Windows 11, la restauration Btrfs après panne volontaire, le pare-feu, tous les tests `tests/diagnostic.sh` et les contrôles du journal privé ont réussi.

L’ISO mono-fichier `zstd` niveau 19 (`55665df`) mesure **2 055 536 640 octets** (1,914 Gio, SHA-256 `4f1b57c731c9d36e8146236cebc2faedb015098c180b5ffda1c5ab3fc22493df`), accompagnée d’un fichier `.torrent` (`btih=71a770702245648b9be0a77d02aa955f82ddba2a`) et de `MAGNET.txt` (plafond technique porté à 4 Gio pour l’évolution future). Le bureau utilise zram avec zstd et démarre les services d’impression à la demande.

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
