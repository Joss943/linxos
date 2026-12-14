<p align="center"><img src="docs/logo.svg" alt="Lynx OS" width="380"></p>

# Lynx OS

> **Version de développement.** Les changements ci-dessous sont en cours de validation sur la branche de revue. La page des versions stables peut présenter une image antérieure. Sauvegarde tes fichiers avant toute installation.
>
> **Anciennes installations.** Les journaux d’installation produits avec le traçage Bash actif peuvent contenir le mot de passe du compte et la phrase de chiffrement. Ne partage pas `/var/log/linxos-installation.log`. [Détails et précautions](docs/journal-installation.md).

Distribution Linux **ultra-légère**, basée sur **Debian 13 « Trixie »**, pour les vieux PC comme pour les récents.
Jeux, cybersécurité, bureautique, développement, programmes Windows.

## Télécharger

**[Télécharger l'ISO de Lynx OS](https://github.com/Joss943/linxos/releases/latest)** (≈ 2 Go, 64 bits)

Écris-la sur une clé USB avec [Rufus](https://rufus.ie), [Balena Etcher](https://etcher.balena.io) ou GNOME Disques,
puis démarre le PC sur la clé : l'installateur Lynx s'ouvre tout de suite, sans compte ni session d'essai.
Il demande la langue, le clavier, le fuseau horaire, le disque (en effaçant tout, ou à côté de Windows
dans la place libre), l'interface (Expert, Windows 11, macOS ou Lite), puis ton nom et ton mot de passe :
ce sera le seul compte de l'ordinateur. Il copie le système de la clé, sans Internet, en quelques minutes.

## Quatre interfaces, un seul système

Au premier démarrage (et à tout moment avec « Apparence Lynx »), choisis ton interface :

| Interface | Ressemble à | Réglages propres |
|---|---|---|
| **Expert** | GNOME | barre du haut « Activités », dock, icônes Sevi, 4 bureaux virtuels (Super+1…4), **palette de commandes** (Super+Maj+P, calculatrice hors ligne), **mosaïque** des fenêtres (Super+T), terminal déroulant (Super+²), **Centre Expert** (DNS, adresse MAC aléatoire, SSH, zram, swappiness, focus suit la souris…), pack d'outils Expert en option |
| **Windows 11** | Windows 11 | thème clair, sombre ou automatique, barre des tâches centrée, menu Démarrer en grille, icônes Win11, réglages rapides en tuiles 2 × 6, ancrage Win+flèches et Win+Z, Win+Maj+flèches (autre écran), bureaux virtuels (Win+Ctrl+D/F4), Win+E/D/R/L/V/X/A/Tab, Alt+F4 |
| **macOS Tahoe** | macOS | apparence claire, sombre ou automatique, menu du logo façon menu Pomme, barre de menus globale, Spotlight (Super+Espace, applis et calculatrice hors ligne), centre de contrôle rust-glass sur GPU Vulkan avec repli Rofi, grille d'applications Lynx, dock arrondi intégré, disposition des fenêtres Ctrl+Cmd+flèches, Cmd+² |
| **Lite** | — | Enlightenment, sans dock : pour les très vieux PC |

Partout : le **lynx** de Lynx OS (menu de démarrage, écran de chargement, connexion, fonds d'écran),
police **Inter**, icônes **Conflux**, effets modernes (picom) qui passent seuls en mode logiciel sur un vieux PC
(`touch ~/.config/linxos/sans-effets` pour les couper).

## Nouveautés des interfaces

- **Calculatrice hors ligne** dans Spotlight et la palette Expert : opérateurs usuels, parenthèses, décimales, `pi` et `e`; Entrée copie le résultat. Le parseur Rust n’interprète pas les expressions comme des commandes.
- **Réglages rapides** Windows/macOS en tuiles 2 × 6. Les actions existantes gardent leur fonctionnement.
- Le moniteur de bureau est visible par défaut dans Expert et masqué dans Windows/macOS; `linxos-interface --moniteur on|off|auto` permet de choisir ou de revenir au profil automatique.
- Détails et validation : [calculatrice hors ligne](docs/calculatrice-hors-ligne.md), [réglages rapides](docs/reglages-rapides.md), [écarts visuels](ECARTS.md), [audit RAM](AUDIT.md).

## Mémoire au repos

Les valeurs affichées en v0.4 sont indicatives et proviennent d'une méthode antérieure. Le nouvel aperçu publie la somme des PSS de session hors Xvfb, le total avec Xvfb et la mémoire physique QEMU séparément; ces mesures ne sont pas interchangeables. Les valeurs du sprint seront ajoutées après validation dans [l'audit](AUDIT.md).

| Interface | RAM au repos |
|---|---|
| Lite | ≈ 70 Mo |
| Expert | ≈ 220 Mo |
| Windows 11 | ≈ 290 Mo |
| macOS Tahoe | ≈ 345 Mo |

## Légèreté sur le disque

| Bureau seul (disque) | Taille |
|---|---|
| **Lynx Desktop** | **2,0 Go** |
| Debian Xfce | 3,1 Go |
| Debian GNOME | 3,9 Go |

Comment : aucun paquet « recommandé », pas de documentation ni de traductions autres que
français et anglais, swap compressé en RAM (zram zstd), MGLRU, systemd-oomd, impression
à la demande, aucune appli lourde imposée.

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
| `linxos-interfaces` | thèmes des quatre interfaces (Orchis, Fluent, MacTahoe, Win11, Conflux, Colloid) |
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
Les logiciels inclus (Debian, Xfce, Enlightenment, Orchis, Fluent, MacTahoe, Win11, Conflux, Colloid, Inter, picom, Wine…) gardent leur propre licence.
