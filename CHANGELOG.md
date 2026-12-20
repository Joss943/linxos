# Notes de version

## En cours sur `review` (Vagues 8, 9 & 10, `92024e2`) · 20 décembre 2026

### Menu rapide `Win+X` & Sécurité `Ctrl+Alt+Suppr` (`linxos-winx`), *À propos* natif (`linxos-apropos`) et Notifications unifiées — Vague 10 (12 surfaces C/GTK3, 0 Kio repos, +0 octet ISO)

- **11ᵉ surface native C/GTK3 — Menu rapide `Win+X` & Écran de sécurité `Ctrl+Alt+Suppr` (`linxos-winx`, 13 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : remplace les **deux derniers menus Rofi de Windows 11** (`linxos-menu-rapide` et `linxos-demarrer --securite`, repli `--rofi` préservé) :
  - Mode `--menu` (`Win+X`, largeur `356 px`, capture `5e-windows-menu-rapide.png`) : carte Fluent clair/sombre (`Dark Bloom`) ancrée au-dessus du bouton Démarrer, toutes les 19 actions visibles sans défilement, icônes symboliques 16 px, séparateurs logiques, rappels de raccourcis (`Win+I/E/S/N/A/R`) et barre Session 4 boutons (*Verrouiller*, *Déconnexion*, *Redémarrer*, *Arrêter*).
  - Mode `--securite` (`Ctrl+Alt+Suppr`, capture `5g-windows-ctrl-alt-suppr.png`) : écran plein à dégradé radial bleu profond Fluent, avatar circulaire + nom utilisateur, 6 pilules d’action avec icônes et chevrons (*Verrouiller*, *Changer d’utilisateur*, *Se déconnecter*, *Gestionnaire des tâches*, *Redémarrer*, *Arrêter*) et bouton *Annuler (Échap)*.
- **12ᵉ surface native C/GTK3 — *À propos de Lynx OS* (`linxos-apropos`, `412 px`, 12 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : remplace `zenity` dans `linxos-a-propos` (repli `--zenity` préservé) par une carte façon *À propos de ce Mac* (`6q-macos-a-propos.png`, feux macOS + barre globale **`À propos`** via `linxos-apropos.desktop`) adaptée aux 4 interfaces, lecture matérielle 100 % pure C (ordinateur, processeur, RAM + zram, stockage, instantanés Btrfs, noyau, interface) et boutons *Mises à jour…*, *Plus d’infos…* et *Copier la fiche* (anonymisée, sans nom d’hôte ni IP).
- **Centre de notifications + Calendrier natif unifié sur macOS Tahoe et Expert (`linxos-rapide --notifications`, 12 Mo PSS, 0 Kio repos)** : ancrage haut-droite sous la barre supérieure (`LINXOS_NOTIF_HAUT=1`), accents Apple `#007aff`/`#0a84ff` (`6r-macos-notifications.png`, barre globale **`Notifications`** via `linxos-rapide.desktop`) et Qogir-Dark `#3584e4` sur Expert, zéro coin noir.
- **Validations Vague 10 (`50663224240`, `50663229422`, `50665907541`)** : **Expert `99,0 Mio`** (`101 426 Kio`), **Windows 11 `100,7 Mio`** (`99,6 Mio` sur `50660333016`), macOS Tahoe `118,4 Mio` (`117,7 Mio` sur `50660333016`), Lite `74,2 Mio` (intacte) ; **QEMU record install graphique `89 s` (−26,4 %)**, chiffrée `69 s`, **record mémoire Windows UEFI 4 Gio `626 Mio / 0 swap` (−53 Mio vs bêta 1, PSS graphique `222,5 Mio`)**, BIOS 1 Gio `413 Mio / 0 swap`, **macOS chiffré LUKS2 `525 Mio / 0 swap` / PSS record `225,7 Mio`**, double rollback Btrfs (clair + LUKS2) + `LYNX_GRUB_REFAIT_OK` + `diagnostic.sh` 100 % verts ; ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**, SHA-256 `7385c80125dcab44458675e0f4cc317e35eb8b8278099837341aabcfb882fcb0`).

### Presse-papiers & Émojis unifiés (`linxos-clip`), menu Logo macOS clair givré, icônes symboliques & Windows 11 < 100 Mio — Vague 9 (0 Kio repos, +0 octet ISO)

- **10ᵉ surface native C/GTK3 unifiée — Presse-papiers & Émojis (`linxos-clip`, `Win+V` & `Win+.`, 9–13 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : remplace les deux menus Rofi (`linxos-presse-papiers`, `linxos-emojis`) et le fork `python3 -c` par une carte flottante de largeur stricte `432 px` adaptée aux 4 interfaces (Fluent clair/sombre Windows 11, verre givré macOS Tahoe avec titre **`Presse-papiers`** dans la barre globale, Qogir-Dark Expert) : onglet *Presse-papiers* avec recherche, **épingles en RAM uniquement (`★`)**, suppression unitaire (`×`), activation 1 clic de `linxos-clipd` + onglet *Émojis & Symboles* (119 entrées classées en 6 catégories), repli `--rofi` conservé.
- **Fidélité macOS Tahoe & Windows 11 + records RAM** :
  - **Menu Logo macOS clair givré (`6c-macos-menu-logo.png`)** : `dark-mode=false` en variante `macos:clair` (les menus déroulants héritent nativement de `MacTahoe-Light` clair givré avec survol `#007aff` tandis que la barre transparente reste blanche et lisible) → **−2,7 Mio PSS sur macOS Tahoe (`117,5 Mio` Xvfb, −11,1 % vs bêta 1 ; record QEMU `225,9 Mio` PSS graphique)**.
  - **3 icônes symboliques natives 16×16** : interrupteurs doubles du Centre de contrôle macOS (`linxos-controle-symbolic`), curseurs Réglages rapides Fluent (`linxos-rapide-symbolic`) et cloche Notifications Fluent (`linxos-notifs-symbolic`), plus pré-rendu PNG 24/48 px du logo Démarrer et précompilation dconf `00-linxos` + garde `mousepad_theme()`.
  - **`Centre Expert` poli (`900×720`)** : marges affinées sans troncature et raccourcis directs SSID Wi-Fi, Palette Expert, Presse-papiers & Émojis et synchronisation OpenPGP AES-256.
- **Validations Vague 9 (`50652552145`, `50652575045`, `50655215275`)** : **Windows 11 sous les 100 Mio au repos (`99,8 Mio`, −21,5 %)**, **macOS Tahoe `117,5 Mio` (−11,1 %)**, Expert `99,3 Mio`, Lite `74,1 Mio` (intacte) ; **records QEMU PSS graphique** UEFI 4 Gio **`222,3 Mio`**, BIOS 1 Gio **`413 Mio / 0 swap`** (`222,3 Mio` PSS), BIOS 384 Mio **`154 Mio` connexion / `203 Mio` session (`31 Mio` swap record)**, macOS chiffré LUKS2 **`525 Mio / 0 swap`** (**`225,9 Mio` PSS / `282 Mo` prog.**), double rollback Btrfs (clair + LUKS2) 100 % vert ; ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**).

### Durcissement complet post-audit (`AUD-01`..`AUD-12`), Palette Expert native, `linxos-tumblerd` et rollback LUKS2 — Vague 8 (0 Kio repos, +0 octet ISO)

- **Fiabilité système & matériel (`AUD-01`..`AUD-04`, `AUD-12`)** :
  - Reconstruction fiable du menu GRUB après restauration Btrfs via `systemd-run --no-block --collect --unit=linxos-grub-maj --on-active=10s` (`linxos-demarrage`), supprimant le marqueur uniquement après succès (`LYNX_GRUB_REFAIT_OK` prouvé en QEMU).
  - Support GPU NVIDIA propriétaire activé dans `linxos-compositeur` (`glx`), `62linxos-gtk4` (`gl`) et `linxos-nvidia` (`options nvidia-drm modeset=1`), et correction du motif `*xe*` → `*" xe"*`.
  - Conservation de `cryptsetup` hors chiffrement disque pour monter les clés USB/disques externes LUKS (seul `cryptsetup-initramfs` est purgé).
  - Détection physique fiable du disque racine Btrfs/LUKS2 (`lsblk -srnpo NAME,TYPE`) et vérification de capacité cible dans `linxos-cle-secours`.
  - **Nouveau test QEMU automatisé de rollback Btrfs sur disque chiffré LUKS2 (`tests/retour-chiffre-qemu.sh`)** : démarrage sur `Instantané 1` → restauration `/@` → redémarrage LUKS2 → vérification pare-feu, `lightdm`, `linxos-docteur`, `diagnostic.sh` et `LYNX_GRUB_REFAIT_OK` (**100 % vert**).
- **Sécurité & mises à jour (`AUD-05`..`AUD-09`, `AUD-11`)** :
  - Pare-feu `nftables` durci : `chain transfert` en `policy drop` (avec exceptions `10.42.0.0/16` et `podman*`/`cni-podman*`), ensemble `set partage_local` restreint au LAN RFC1918 avec expiration noyau automatique à 30 min, et écoute HTTP `linxos-partage-local` liée uniquement à l’IP LAN.
  - Dispatcher Wi-Fi `80-linxos-profil-ssid` restreint au fichier root `/etc/linxos/reseau-profils.toml` (jamais `/home/*`) avec résolution du vrai SSID via `nmcli`, et arrêt du partage Wi-Fi sur profil `bureau`/`public`.
  - Chiffrement authentifié OpenPGP AES-256 (`gpg --symmetric --s2k-mode 3 --s2k-digest-algo SHA512 --s2k-count 65011712`, repli `openssl -iter 600000`) dans `linxos-profil-sync` avec rétrocompatibilité et `--mdp-fichier`.
  - `linxos-maj` : vérification APT + Flatpak unifiée sans double instantané Btrfs (`/run/linxos-instantane-apt`) ; miroir APT signé des `.deb` ArtCraft (`wordcraft`, `gridcraft`, `deckcraft`) ajouté dans `depot.yml` / `paquets/applications.sh --artcraft` ; `#![forbid(unsafe_code)]` dans `linxos-exe`.
- **9ᵉ surface native C/GTK3 & records RAM/boot (`AUD-10`, `linxos-pal`, `linxos-tumblerd`)** :
  - **Palette de commandes Expert native C/GTK3 (`linxos-pal`, 12 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : `740×548`, 7 pilules de catégories (`Tab`), badges colorés et raccourcis, calcul/conversions/UUID/mdp en direct, fermeture `Échap`, repli `--rofi`.
  - **Enveloppe C `linxos-tumblerd`** libérant `tumblerd` après 16 s d’inactivité + `GIO_USE_VOLUME_MONITOR=unix` et `MALLOC_ARENA_MAX=1` ; retrait de `xfce4-notifyd` (remplacé par `org.lynxos.Notifications.service`), `light-locker` et `networking.service` redondant.
- **Validations Vague 8 (`50632887445`, `50632868041`, `50635143430`)** : **records Xvfb** Windows 11 **`100,3 Mio`** (**−21,1 %** vs bêta 1), macOS Tahoe **`120,1 Mio`** (**−9,2 %**), Lite **`74,0 Mio`** (**−4,8 %**), Expert **`99,0 Mio`** ; **record démarrage BIOS 1 Gio `4,413 s`**, UEFI 4 Gio **`4,956 s`** / **`637 Mio`** / **PSS graphique record `222,4 Mio`**, macOS chiffré 3 Gio **`527 Mio`** / **PSS record `228,9 Mio`**, install graphique **92 s** / chiffrée **56 s**, double rollback Btrfs (clair + LUKS2) 100 % vert ; ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**).

## [0.5.0 bêta 4](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.4) · 19 décembre 2026 (Vague 7, `81c116a`)

### Launchpad / Applications, Activités Expert, Quick Look unifié et passe RAM — Vague 7 (0 Kio repos, +0 octet ISO)

- **Launchpad / Applications macOS Tahoe & Vue Activités Expert natifs C/GTK3 (`linxos-grille`, 14–16 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : carte givrée Tahoe clair/sombre (`6m`, `6n`, barre globale **`Applications`** via `linxos-grille.desktop`) ou Qogir-Dark Expert (`2-expert-activites` avec bandeau interactif des 4 bureaux virtuels `Alt+1..4`), recherche + calcul live, filtres par catégories (`Toutes`, `Internet`, `Bureautique`, `Multimédia`, `Système`, `Outils`, touche `Tab`), 3 rangées pleines sans troncature, repli `--rofi` conservé ; Windows 11 conserve son garde-fou strict redirigeant `linxos-activites` vers `linxos-demarrer`.
- **Quick Look unifié natif C/GTK3 sur les 4 interfaces (`linxos-look` / `linxos-apercu`, 13–14 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : aperçu instantané hors ligne adapté au thème actif (Windows 11, macOS Tahoe, Expert, Lite) — images `GdkPixbuf` avec dimensions px (`6o`, barre globale **`Aperçu rapide`**), texte/code monospace (`2g`), dossiers, archives (`zip`/`tar`/`7z`), PDF, médias MPV et hexadécimal ; `Espace`/`Échap`/`q` ferme instantanément, `Entrée` ouvre, bouton *Copier chemin*, repli `--externe`.
- **Passe RAM profonde sans perte fonctionnelle (Lite visuellement intact)** : seuils glibc `MALLOC_MMAP_THRESHOLD_=65536` / `MALLOC_TRIM_THRESHOLD_=32768` (`60linxos-xdg`, `linxos-lite-session`, `greeter`), détournement réversible de `gphoto2.monitor` sans `gphoto2` (`udisks2` et `mtp` Android préservés, −1,5 Mio sur Windows 11), `show-thumbnails=false` par défaut dans `xfce4-desktop.xml`, et `malloc_trim(0)` différé dans `linxos-moniteur`.
- **Validations Vague 7 (`50536920752`, `50536942550`, `50539547663` & `50536642916`)** : **records Xvfb** Expert **98,3 Mio** (−5,1 %), Windows 11 **103,4 Mio** (103,2 sur `50534063623`, −18,7 %), macOS Tahoe **120,3–121,2 Mio** (−8,3 à −9,0 %), Lite **74,1 Mio** (−4,6 %) ; **record QEMU macOS chiffré 3 Gio `515 Mio / 0 swap`** (−34 Mio vs bêta 1), BIOS 1 Gio **433 Mio / 0 swap**, UEFI 4 Gio **629–640 Mio / 0 swap** (boot **4,973 s** sur `50536642916`), BIOS 384 Mio session ouverte **193 Mio / 36 swap** ; ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**).

## [0.5.0 bêta 3](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.3) · 19 décembre 2026 (Vagues 3 à 6, `602cb6e`)

Publication officielle de l’ISO validée Vague 6 (`1,918 Gio` + `.torrent` WebSeed BEP-19) et déploiement du nouveau site interactif + dépôt APT signé (`0.1.21`) sur [joss943.github.io/linxos/](https://joss943.github.io/linxos/).

### Snap Layouts visuels, Vue des tâches et Mission Control natifs C/GTK3 — Vague 6 (0 Kio repos, +0 octet ISO)

- **Snap Layouts visuels Windows 11 & Assistant d’ancrage natifs C/GTK3 (`linxos-snap`, 8 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : 6 schémas géométriques Fluent proportionnels cliquables (50/50, 66/33, 33/33/33, 50+quarts, 4 quarts, haut/bas) clair et sombre + pilules rapides (Focus 74 %, Agrandir, Centrer, Grille, Colonnes, Origine) + filtre clavier en direct + Assistant d’ancrage natif (`--choisir`), repli `--rofi`.
- **Vue des tâches Windows 11 (`Win+Tab`) & Mission Control macOS Tahoe (`Ctrl+Haut`) natifs C/GTK3 (`linxos-vue`, 10–11 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : cartes visuelles des fenêtres ouvertes avec vraies icônes d’applications We10X / MacTahoe, bande interactive des bureaux virtuels (en bas sous Windows 11) ou **Espaces / Spaces** (en haut sous macOS, barre globale affichant **`Mission Control`** via `linxos-vue.desktop`), suppression définitive du faux champ « Recherche Spotlight », repli `--rofi`.
- **Centre Expert agrandi (`880×690`)** : affichage complet des réglages sans troncature en bas de fenêtre.
- **Validations Vague 6 (`50520076122`, `50520095184`, `50522705243`)** : Expert **99,6 Mio**, Windows 11 **104,6 Mio** (−17,8 %), macOS Tahoe **121,1 Mio** (−8,4 %), Lite **74,4 Mio** ; QEMU UEFI 4 Gio **632 Mio / 0 swap** (`picom` actif), BIOS 1 Gio **442 Mio / 0 swap**, macOS chiffré **530 Mio / 0 swap**, restauration Btrfs + pare-feu + AppArmor 100 % verts ; ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**).

### Menus natifs C/GTK3 et refonte site — Vague 5 (0 Kio au repos, +0 octet ISO)

- **Menu Démarrer Windows 11 natif C/GTK3 (`linxos-menu`, 14 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : barre de recherche Fluent avec filtrage et calcul/conversions en direct, grille **Épinglé 6×3** (libellés propres sur 2 lignes), section **Récents · 100 % local** (zéro pub), bascule interne *Toutes les applications* (`Alt+2`), menu *Alimentation* Fluent (`Alt+1`), pied compte + Paramètres + Alimentation, repli `--rofi` préservé.
- **Spotlight macOS Tahoe natif C/GTK3 avec panneau d’aperçu en direct (`linxos-spot`, 14 Mo PSS ouvert, 0 Kio repos, zéro coin noir)** : résultats groupés (`CALCUL & CONVERSION`, `APPLICATIONS`, `FICHIERS LOCAUX`, préfixes Raycast), **panneau d’aperçu latéral en direct** (résultat géant + pastille couleur CSS `#hex` live, icône 64 px d’application, miniatures images & extraits texte + taille/date pour les fichiers), titre **`Spotlight`** dans la barre globale macOS (`StartupWMClass=linxos-spot`), repli `--rofi` préservé.
- **Site vitrine interactif (`web/index.html`) et fiabilisation workflows** : refonte complète du site (sélecteur interactif de vues clair/sombre par interface, lightbox plein écran, tableau de performances Xvfb + QEMU mesurées, carte dépôt APT), migration de `depot.yml` sur miroir ECR avec cache Rust et ouverture d’`iso.yml` aux branches `sprint-*`.
- **Validations Vague 5 (`50513303336`, `50513327160`, `50515887773`)** : Expert **99,0 Mio**, Windows 11 **104,7 Mio** (−17,7 %), macOS Tahoe **120,8 Mio** (−8,6 %), Lite **74,7 Mio** ; QEMU UEFI 4 Gio **633 Mio / 0 swap** (`picom` actif), **record BIOS 1 Gio `413 Mio / 0 swap`**, **BIOS 384 Mio session ouverte `196 Mio` (`35 Mio` swap vs `82 Mio`)**, macOS chiffré **529 Mio**, installation graphique **92 s** / chiffrée **60 s**, ISO inchangée à **`2 059 567 104` octets** (**1,918 Gio**).

### Nouveautés et finitions Vague 4 (0 Mio au repos)

- **Centre de notifications et Calendrier Fluent natif C/GTK3 sur Windows 11 (`linxos-rapide --notifications`, `Win+N`)** : deux cartes Fluent flottantes arrondies clair/sombre (**Notifications** avec bascule *Ne pas déranger*, *Tout effacer* et historique défilable + **Calendrier** `GtkCalendar` interactif avec date du jour accentuée `#0067c0` / `#4cc2ff`), **0 Kio au repos**, **12 Mo PSS** ouvert, **zéro coin noir** (repli Rofi préservé via `--rofi`).
- **Finitions visuelles Windows 11, macOS Tahoe et Thunar** : affichage du **SSID Wi-Fi connecté** dans les réglages rapides Windows 11, remplacement de `Son · ?` par `Son · 50%` dans `rust-glass`, injection CSS ciblée `css_panneau()` (filet supérieur 1 px + pilules de survol Windows 11, ombre de lisibilité sur la barre transparente macOS + pilules sur les docks macOS/Expert), **onglets natifs Thunar** activés par défaut et `.desktop` `linxos-verre.desktop` (`StartupWMClass=linxos-verre`) affichant **`Centre de contrôle`** dans la barre globale macOS.
- **Productivité Expert opt-in** : **coins chauds configurables en C/Xlib pur** (`/usr/libexec/linxos/linxos-coins`, **0 Kio** désactivé par défaut, **341 Kio PSS** activé, ignore automatiquement le plein écran, piloté depuis le Centre Expert et la palette) et **profils de terminal déroulant enrichis** (`linxos-terminal-profils` : `dev`, `cyber`, `--historique` et `--help`).
- **Records de performances mesurés (`50500246286`, `50500268043`, `50502334704`)** : **démarrage UEFI sous les 5 secondes en `4,853 s`** (−17,8 % vs bêta 1, dépassant la cible −15 %), installation graphique **91 s**, installation chiffrée **65 s**, Windows UEFI 4 Gio à **`625 Mio` utilisés / `226,7 Mio` PSS** (`picom` actif, −54 Mio vs bêta 1), macOS chiffré 3 Gio à **`529 Mio` utilisés / `229,0 Mio` PSS**, sessions Xvfb à **99,1 Mio** (Expert), **103,4 Mio** (Windows 11, **−18,7 %**), **121,2 Mio** (macOS Tahoe) et **74,5 Mio** (Lite) ; ISO mono-fichier inchangée à **`2 059 567 104` octets** (**1,918 Gio**, `< 2 Gio`).

### Correctifs critiques terrain (P0) — Vague 3

- **Windows 11 100 % sans menu GNOME** : `session-init` respecte désormais le profil choisi (`Super_L` et `Super_R` → `linxos-demarrer`), garde-fou dans `linxos-activites` empêchant toute ouverture de la vue Activités GNOME sur Windows 11, nouvelle **Vue des tâches Windows 11** dédiée (`linxos-vue-taches`, `Win+Tab`) et pré-application complète de la barre Windows 11 dès l’installation (zéro flash GNOME au premier démarrage).
- **Installateur : fin de la relance en boucle après installation** : drapeau `/run/linxos-installe-ok` arrêtant la boucle `session-installation`, éjection automatique du média ISO `/dev/sr*` au redémarrage + hook systemd `linxos-eject-live` (purgé du système installé), et nouvelle entrée de démarrage live « Démarrer Lynx OS déjà installé (disque dur) » dans GRUB et Syslinux.
- **Zéro dépendance `xdotool` (Xlib natif en C)** : commandes `toutes-fenetres`, `activer` (bascule automatique sur le bureau de la fenêtre cible) et `envoyer-bureau` intégrées dans `linxos-ancrage.c` pour `linxos-vue-taches`, `linxos-mission-control` (index bureau corrigé `1 / N` + liste des fenêtres ouvertes) et `linxos-regles-fenetres` (doté d’un menu interactif).

### Fidélité visuelle, outils complétés et compatibilité (0 Mio RAM au repos) — Vague 3

- **Fonds d’écran sombres dédiés automatiques** : `linxos-windows-sombre` (Windows 11 Dark Bloom) et `linxos-macos-sombre` (macOS Tahoe Night) basculent automatiquement avec le mode clair/sombre dans `linxos-interface`, tout en respectant un fond personnel défini via `--fond`.
- **Barre des tâches et menu Démarrer Windows 11** : ajout des boutons cliquables **Réglages rapides** (`Win+A`) et **Notifications** (`Win+N`) directement dans la barre des tâches, menu Démarrer élargi (`676 px`), icône distincte pour Mises à jour Lynx OS et épingles enrichies.
- **Nouveaux outils hors ligne et visibilité complète dans les menus** : créateur de **clé USB de secours** (`linxos-cle-secours`), **partage local de fichiers par QR code** sans cloud (`linxos-partage-local`, intégré au clic droit Thunar), **gestionnaire de démarrage** graphique (`linxos-demarrage`), bascule automatique de profil réseau par **SSID Wi-Fi** (`80-linxos-profil-ssid`), assistant graphique **`linxos-profil-sync --gui`**, guide de réparation **`linxos-docteur --reparer-chroot`**, et **15 nouveaux lanceurs `.desktop`** rendant l’ensemble des outils Lynx visibles dans les 4 interfaces.
- **Compatibilité matérielle et bureautique prête à l’emploi** : ajout de `exfatprogs`, `ntfs-3g` (clés USB/disques Windows & macOS), `mtp-tools` (téléphones Android), `gparted`, `file` (aperçu Quick Look), `sound-theme-freedesktop` et polices compatibles Windows Office (`fonts-liberation`, `fonts-crosextra-carlito`, `fonts-crosextra-caladea`) pour ArtCraft et Wine — pour seulement +4 Mio sur l’ISO (`2 059 567 104` octets / **1,918 Gio**, toujours < 2 Gio).

## [0.5.0 bêta 2](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.2) · 16 décembre 2026

### Intelligence locale hors ligne (Vague 2)

- **Lanceur et calculateur Rust intelligents (`linxos-lanceur`, `linxos-calcul-mode`)** : classement adaptatif par fréquence d’utilisation (`liste intelligents`), fichiers récents locaux (`recents`), pourcentages naturels (`15% de 240`, `120 + 20%`), conversions de couleurs CSS (`#38a3f0 in rgb` / `hsl` / `hex`), horloges mondiales hors ligne sur 24 villes (`heure tokyo`), générateur cryptographique de mots de passe (`mdp 20`) et d’`uuid` v4 via `/dev/urandom`, décalages de dates (`+30 jours`, `semaine`).
- **Assistant et automatisation à 0 Mo au repos** : assistant système proactif (`linxos-assistant`, bilan RAM/disque/batterie/sécurité/mises à jour + correctifs 1 clic), règles TOML de placement de fenêtres (`linxos-regles-fenetres`), bascule d’alimentation automatique secteur/batterie sur événement `udev` (`85-linxos-alimentation.rules`, opt-in), action Thunar « Copier le chemin ».

### Fidélité visuelle Windows 11 et macOS Tahoe

- **Panneau de réglages rapides Windows 11 natif C/GTK3 (`linxos-rapide`, `Win+A`)** : grille Fluent 3×3 clair/sombre (tuiles actives `#0067c0` / `#4cc2ff`), curseurs temps réel volume (`wpctl`) et luminosité, barre de pied batterie/énergie/réseau/paramètres, coins arrondis 12 px adaptatifs (**0 Kio au repos**, **12 Mo PSS** ouvert ; repli Rofi `--rofi`).
- **Menu Démarrer, Snap Layouts et notifications Windows 11** : vue **Récents ›** 100 % locale (`Alt+3`), calculs/outils inline dans la barre de recherche, Snap Layouts `Win+Z` en grille 2 colonnes Fluent, Centre de notifications (`Win+N`) et mode sombre intégral.
- **macOS Tahoe Liquid Glass et bureau** : panneau `rust-glass` 0.4.0 clair lumineux & sombre avec curseurs volume/luminosité et état énergie, barre supérieure transparente fidèle Tahoe + dock Liquid Glass clair/sombre, Spotlight adaptatif avec fichiers récents (`Alt+3`), **Mission Control** léger (`Ctrl+Haut`), entrée *Mises à jour logicielles…* dans le menu logo.

### Optimisation mémoire et système

- **Notifications et presse-papiers C natifs** : `linxos-notifyd` (C/Cairo, 0 Kio au repos, remplace `xfce4-notifyd` ~16 Mio) et `linxos-clipd` (C/Xlib, ~339 Kio, opt-in en RAM `tmpfs`, remplace `xfce4-clipman` ~12 Mio).
- **Sessions allégées** : remplacement de `light-locker` par `dm-tool lock` (−9 à −11 Mio en session installée), désactivation de PipeWire/WirePlumber pour le compte `lightdm` (−15 à −23 Mio à la connexion), `greeter` à tampon unique (−6 Mio), pré-rendu PNG 48×48 de la Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement des greffons `tumblerd` désactivés et d’`afc.monitor`, `lxpolkit` isolé, réglages `malloc` / `journald` / `vm.vfs_cache_pressure` et caches Enlightenment Lite.
- **Mesures validées Vague 2 (`55665df` / `4a24e5f`)** : sessions Xvfb à **99,0 Mio** (Expert), **104,4 Mio** (Windows 11, −17,9 %), **120,1 Mio** (macOS Tahoe, −9,2 %), **74,4 Mio** (Lite) ; démarrage UEFI à **5,451 s** (−7,7 %) ; QEMU UEFI 4 Gio à **640 Mio utilisés / 231,6 Mio PSS** avec `picom` actif ; macOS chiffré 3 Gio à **528 Mio utilisés / 234,6 Mio PSS** ; BIOS 1 Gio à **0 Mio swap**.
- **ISO `zstd-19` et BitTorrent** : installation graphique en **92 s** (vs 121 s) et chiffrée en **64 s** (vs 93 s) ; ISO mono-fichier **2 055 536 640 octets** (1,914 Gio) + génération automatique de `.torrent` et `MAGNET.txt` (`paquets/generer-torrent.py`, plafond mono-fichier 4 Gio).

### Nouveautés bureau, Cockpit Expert et outils hors ligne

- **Productivité et système** : snippets TOML (`Super+Maj+K`), 96 emojis (`Win+.`), routines TOML (`linxos-actions`, `Super+Maj+A`), espaces de travail (`linxos-espaces`), mosaïque/grille avec marges (`linxos-ancrage`), capture unifiée (`linxos-capture`, `Super+Maj+S`), Cockpit Expert (sécurité en direct, profils réseau `linxos-profil-reseau`, onglet Conteneurs & VM), gestionnaire de mises à jour avec instantané auto (`linxos-maj`), restauration fichier par fichier Btrfs (`linxos-restaurer-fichier`), modes d’alimentation (`linxos-energie`), migration de profil chiffrable AES-256 (`linxos-profil-sync`), diagnostic `--securite` / `--disque` / `--batterie` / `--materiel`, températures et batterie dans `linxos-taches`.
- **Correctifs installateur et CI** : seuil RAM 4 Go corrigé à `< 2,5 Go` (garde `picom` actif dès 3 Go), garde `< 750 Mo` dans `linxos-compositeur`, icônes de bienvenue, contraste disque sélectionné, vignettes d’interfaces actualisées et miroir `public.ecr.aws` en CI.

## [0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1) · 15 décembre 2026

### Installation et récupération

- Une seule ISO pour PC 64 bits. Quinze fonds d’écran facultatifs de plus de 8 Mio sont exclus de la construction. Le fond Lynx de Lite et les applications sont conservés.
- Le journal d’installation reste accessible à l’administrateur et ne trace plus les commandes contenant le mot de passe. [Précautions pour les versions antérieures](docs/journal-installation.md).
- L’installateur peut extraire directement le volume SquashFS avec deux travailleurs. La copie classique reste disponible pour les machines disposant de moins de 512 Mio libres et les sources ordinaires.
- Le scénario de restauration QEMU sélectionne l’instantané initial, restaure, redémarre et vérifie le fichier personnel témoin et le pare-feu.

### Applications et bureau

- Windows adopte We10X, macOS conserve MacTahoe et Expert utilise Qogir Dark dans le dock, la grille Activités et la palette de commandes. Les profils qui conservent les anciens réglages par défaut sont migrés à la connexion.
- Brave Origin remplace GNOME Web sur les quatre profils de l’ISO.
- WordCraft, GridCraft et DeckCraft remplacent AbiWord et Gnumeric et ajoutent les présentations. Les variantes en ligne de commande supplémentaires sont exclues de l’image.
- Spotlight et la palette Expert partagent une calculatrice Rust locale. Entrée copie le résultat.
- Les réglages rapides ont douze tuiles. Le profil macOS propose le panneau rust-glass avec repli Rofi.
- La préférence du moniteur de bureau peut suivre le profil ou rester explicite. Le processus de connexion GTK utilise Cairo sans initialiser le rendu GL.

### Diagnostic

- Le Docteur affiche l’état du PC hors ligne, l’historique des paquets et les ports en écoute.
- Le rapport exporté exclut les identifiants réseau et les journaux. Il refuse de remplacer un fichier existant.

Les méthodes et les limites des tests figurent dans [AUDIT.md](AUDIT.md) et [ECARTS.md](ECARTS.md). La version 0.5.0 bêta 1 est une préversion pour PC 64 bits.
