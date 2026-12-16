<p align="center"><img src="docs/logo.svg" alt="Lynx OS" width="380"></p>

# Lynx OS

> **Lynx OS 0.5.0 bêta 1 (et branche `review` en développement).** Les [quatre profils](https://github.com/Joss943/linxos/actions/runs/49659182940) et l’[installation complète avec restauration Btrfs et chiffrement](https://github.com/Joss943/linxos/actions/runs/49663364476) ont passé les tests du commit `621fe71`. Sauvegarde tes fichiers avant toute installation.
>
> **Anciennes installations.** Les journaux d’installation produits avec le traçage Bash actif peuvent contenir le mot de passe du compte et la phrase de chiffrement. Ne partage pas `/var/log/linxos-installation.log`. [Détails et précautions](docs/journal-installation.md).

Distribution Linux **ultra-légère**, basée sur **Debian 13 « Trixie »**, pour les vieux PC comme pour les récents.
Jeux, cybersécurité, bureautique, développement, programmes Windows.

## Télécharger

**[Télécharger l’ISO de Lynx OS 0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.1/linxos-amd64.hybrid.iso)** · PC 64 bits · un seul fichier de 1,93 Go.

Avant utilisation, compare son [empreinte SHA-256](https://github.com/Joss943/linxos/releases/download/0.5.0-beta.1/SHA256SUMS) avec celle indiquée sur la [page de la bêta](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1). La [version précédente](https://github.com/Joss943/linxos/releases/tag/v0.4) reste disponible.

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
| **Windows 11** | Windows 11 | thème clair, sombre ou automatique, barre des tâches centrée, menu Démarrer en grille, icônes We10X, réglages rapides en tuiles 2 × 6, ancrage Win+flèches et Win+Z, Win+Maj+flèches (autre écran), bureaux virtuels (Win+Ctrl+D/F4), Win+E/D/R/L/V/X/A/Tab, Alt+F4 |
| **macOS Tahoe** | macOS | apparence claire, sombre ou automatique, icônes MacTahoe, menu du logo façon menu Pomme, barre de menus globale, Spotlight (Super+Espace, applis et calculatrice hors ligne), centre de contrôle rust-glass sur GPU Vulkan avec repli Rofi, grille d'applications Lynx, dock arrondi intégré, disposition des fenêtres Ctrl+Cmd+flèches, Cmd+² |
| **Lite** | — | Enlightenment, sans dock : pour les très vieux PC |

Partout : le **lynx** de Lynx OS (menu de démarrage, écran de chargement, connexion, fonds d'écran),
police **Inter**, icônes propres à chaque profil, effets modernes (picom) qui passent seuls en mode logiciel sur un vieux PC
(`touch ~/.config/linxos/sans-effets` pour les couper).

## Nouveautés du sprint

- **Optimisation mémoire profonde (passes 1 à 3)** : démon de notifications C/Cairo **`linxos-notifyd`** (0 Kio au repos), presse-papiers mémoire C/Xlib **`linxos-clipd`** (~337 Kio, opt-in), remplacement de `light-locker` par `dm-tool lock`, arrêt de PipeWire/WirePlumber sous le compte `lightdm`, `greeter` à tampon unique (66–67 Mio), pré-rendu PNG 48×48 de la Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement des greffons `tumblerd` désactivés et d’`afc.monitor`, réglage `lxpolkit` et `malloc`. Windows 11 perd **−22,4 Mio (−17,6 %)** sous Xvfb et **−48 Mio utilisés / −40,6 Mio PSS** dans QEMU UEFI 4 Gio (avec `picom` désormais actif).
- **Lanceur universel et Cockpit Expert hors ligne** : `linxos-lanceur` (Rust) ajoute convertisseur scientifique/unités/bases, recherche locale de fichiers, **snippets TOML** (`Super+Maj+K`), **96 emojis** (`Win+.`) et **routines TOML** (`Super+Maj+A`). Le **Centre Expert** devient un cockpit complet (sécurité en direct, profils réseau Maison/Bureau/Public, conteneurs & VM Podman/Distrobox/Quickemu/Kali, mises à jour `linxos-maj`, restauration fichier par fichier `linxos-restaurer-fichier`, synchronisation de profil `.tar.zst`/AES-256 `linxos-profil-sync`). [Guide complet](docs/outils-expert.md).
- **Fidélité Windows 11 et macOS Tahoe** : mode sombre synchronisé (barre des tâches Windows, dock macOS, Mousepad, `rust-glass` sombre), Centre de notifications Windows (`Win+N`), curseurs temps réel volume et luminosité dans `rust-glass` 0.4.0, capture d’écran unifiée (`Super+Maj+S`), diagnostic étendu (`--securite`, `--disque`, `--batterie`, `--materiel`). [Réglages rapides](docs/reglages-rapides.md) · [Diagnostic](docs/diagnostic.md).
- **Compression SquashFS `zstd` + distribution BitTorrent** : installation graphique ramenée à **91 s** (vs 121 s) et chiffrée à **71 s** (vs 93 s) ; génération automatique de `.torrent` et `MAGNET.txt` (plafond mono-fichier porté à 4 Gio, image actuelle à **1,914 Gio**).
- **Correctifs installateur et système** : 11 bugs recensés et 10 corrigés dans [BUGS.md](BUGS.md) (seuil RAM 4 Go corrigé à `< 2,5 Go`, icônes de bienvenue, contraste disque, vignettes fraîches, `DeprecationWarning` du greeter, tolérance `HOME` absent sous systemd).
- **Socle préservé** : Brave Origin, suite ArtCraft (WordCraft, GridCraft, DeckCraft), Wine 32/64, thèmes Qogir-Dark / We10X / MacTahoe / Conflux, Lite intact, Secure Boot, NVIDIA, LUKS, Btrfs, nftables, AppArmor. [Applications](docs/applications.md) · [Icônes](docs/icones.md) · [Bilan complet](BILAN.md).

## Captures des quatre interfaces

Clique sur une capture pour l’ouvrir en pleine résolution. Les consommations à côté des noms correspondent aux sessions au repos sous Xvfb (run [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940)), avant l’ouverture des menus et des fenêtres.

| Expert · 98,3 Mio | Windows 11 · 104,9 Mio |
|---|---|
| [![Activités et recherche](web/img/2-expert-activites.png)](web/img/2-expert-activites.png) | [![Menu Démarrer avec Brave Origin et ArtCraft](web/img/5-windows-demarrer.png)](web/img/5-windows-demarrer.png) |
| **macOS Tahoe · 121,4 Mio** | **Lite · 74,5 Mio** |
| [![Bureau macOS et dock](web/img/6-macos.png)](web/img/6-macos.png) | [![Bureau Lite avec Thunar](web/img/8-lite-fenetre.png)](web/img/8-lite-fenetre.png) |

<details>
<summary>Voir les thèmes clairs et sombres, le dock, la palette, les réglages et ArtCraft</summary>

| Grille Windows | Centre de contrôle macOS |
|---|---|
| [![Réglages rapides](web/img/5d-windows-reglages-rapides.png)](web/img/5d-windows-reglages-rapides.png) | [![Panneau rust-glass](web/img/6i-macos-verre.png)](web/img/6i-macos-verre.png) |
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

La somme des PSS attribue à chaque processus sa part des pages partagées. L’[aperçu des quatre profils (`49659182940`)](https://github.com/Joss943/linxos/actions/runs/49659182940) utilise un écran virtuel Xvfb et arrondit après addition. Les mesures de la machine entière dans QEMU figurent dans [l’audit](AUDIT.md).

| Interface | 0.5.0-beta.1 | Actuel (session seule) | Avec Xvfb | Écart |
|---|---:|---:|---:|---:|
| Expert | 103,6 Mio | **98,3 Mio** | 189,3 Mio | −5,3 Mio (−5,2 %) |
| Windows 11 | 127,2 Mio | **104,9 Mio** | 197,2 Mio | −22,4 Mio (−17,6 %) |
| macOS Tahoe | 132,2 Mio | **121,4 Mio** | 213,6 Mio | −10,9 Mio (−8,2 %) |
| Lite | 77,7 Mio | **74,5 Mio** | 141,0 Mio | −3,2 Mio (−4,1 %) |

### RAM du système installé

Dans [QEMU (`49663364476`)](https://github.com/Joss943/linxos/actions/runs/49663364476), `free -m` mesure la mémoire utilisée par toute la machine virtuelle. Ces essais sont indépendants des mesures sous Xvfb.

| Profil et configuration | Écran de connexion | Session ouverte | PSS graphique | Échange utilisé |
|---|---:|---:|---:|---:|
| [Windows 11, UEFI, 4 Gio](docs/captures/gui-uefi-session.png) *(picom actif)* | **537 Mio** *(−18)* | **631 Mio** *(−48)* | **226,2 Mio** (`231 621 Kio`) | 0 Mio |
| [macOS, disque chiffré, 3 Gio](docs/captures/chiffre-3-session-macos.png) | **465 Mio** *(−64)* | **527 Mio** *(−22)* | **229,3 Mio** (`234 833 Kio`) | 0 Mio |
| [Windows 11, BIOS, 1 Gio](docs/captures/gui-bios1g-session.png) *(picom actif)* | **330 Mio** *(−20)* | **441 Mio** | 239,3 Mio (`245 079 Kio`) | **0 Mio** *(−23)* |
| Windows 11, BIOS, 384 Mio | **161 Mio** *(−6)* | — *(non confirmée)* | — | 19 Mio (connexion) |

À 384 Mio, la connexion démarre mais l’ouverture de session reste aléatoire selon les essais ; cette configuration demeure déconseillée. Les mesures globales d’Expert et de Lite dans QEMU restent à effectuer.

## Image d’installation

Sur les [essais QEMU du commit `621fe71`](BILAN.md) (ISO [`49659140375`](https://github.com/Joss943/linxos/actions/runs/49659140375)), l’installation graphique passe de **197 s (v0.4) / 121 s (bêta 1) à 91 s**, et l’installation chiffrée de **179 s / 93 s à 71 s**. La restauration Btrfs après panne volontaire, le pare-feu, tous les tests `tests/diagnostic.sh` et les contrôles du journal privé ont réussi.

L’ISO mono-fichier `zstd` niveau 19 (`621fe71`) mesure **2 055 536 640 octets** (1,914 Gio, SHA-256 `4fb3e173eb4a3883be8dbb9b1f4a971d1525c42ecc3146a693c2b47f9a6710f2`), accompagnée d’un fichier `.torrent` et de `MAGNET.txt` (plafond technique porté à 4 Gio pour l’évolution future). Le bureau utilise zram avec zstd et démarre les services d’impression à la demande.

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
