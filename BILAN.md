# Bilan de la version de développement de Lynx OS

La branche `review` réunit `sprint-24h`, `sprint-interfaces` et `sprint-systeme`. La [préversion 0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1) conserve `main` et la version v0.4 en place. Le [journal](JOURNAL.md) retrace les travaux réellement effectués. Les trois missions de 24 h ne constituent pas trois campagnes de 24 h intégralement exécutées.

**Point important pour les anciennes installations.** La trace de l’ancien installateur pouvait enregistrer le mot de passe du compte et la phrase LUKS. Ne pas partager le journal. Lire les [précautions](docs/journal-installation.md). La correction couvre les nouvelles installations.

## Image et essais système — Vague 5 (`9b38368`, branche `sprint-v5` → `review`)

Les trois validations complètes sur la vague 5 (`sprint-v5` fusionnée dans `review`, prête pour une publication `0.5.0-beta.3` sur feu vert utilisateur) sont **100 % vertes** :
- **Aperçu des quatre interfaces (Xvfb)** : [`50513303336`](https://github.com/Joss943/linxos/actions/runs/50513303336) (16 min 45 s) — **Menu Démarrer Windows 11 natif C/GTK3** (`linxos-menu`, 14 Mo PSS, zéro coin noir, recherche + calcul en direct, Récents locaux, Toutes les apps, Alimentation Fluent), **Spotlight macOS Tahoe natif C/GTK3 avec aperçu en direct** (`linxos-spot`, 14 Mo PSS, zéro coin noir, barre `Spotlight`, calcul `14` & pastille couleur `#38a3f0`), Centre de notifications + Calendrier Fluent (`5s`/`5u`), Réglages rapides (`5d`/`5r`), `rust-glass` (`6i`/`6j`), coins chauds Expert (`343 Kio`) et `cargo test --offline`.
- **Construction ISO mono-fichier `zstd` niveau 19 + `.torrent`** : [`50513327160`](https://github.com/Joss943/linxos/actions/runs/50513327160) (22 min 23 s)
- **Batterie QEMU complète** : [`50515887773`](https://github.com/Joss943/linxos/actions/runs/50515887773) (22 min 40 s) — installation graphique (**92 s**), installation chiffrée (**60 s**), UEFI 4 Gio (**633 Mio**, `0 swap`, `picom` actif), **record BIOS 1 Gio (`413 Mio`, `0 swap`, `picom` actif)**, session BIOS 384 Mio ouverte (`196 Mio`, `35 Mio` swap vs `82 Mio` en bêta 1), restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), macOS chiffré 3 Gio (**529 Mio**).

SHA-256 de l’image `9b38368` (`2 059 567 104` octets / 1,918 Gio, +0 octet vs Vagues 3 & 4) et de son `.torrent` (`btih=e44a72324fa0ccc04f685ca5a87dfdc6d6e65ea4`) :

```text
60877697b7b5d43074892038d9fa45bd181fa02e8c2ccf3812592ff5847c867e  linxos-amd64.hybrid.iso
33198b498a391d1e55a089ce72c4b7097c2ffd4b9b9cf218f415d7ffa89bb0af  linxos-amd64.hybrid.iso.torrent
```

Comparaison réelle avant (`0.5.0-beta.1`, `611db6c`, runs `49423962575` / `49423963703`) et après Vague 5 (`9b38368`, runs `50513303336` / `50515887773`) :

| Mesure | `0.5.0-beta.1` | `0.5.0-beta.2` (Vague 2) | Final Vague 5 (`9b38368`) | Écart vs bêta 1 |
|---|---:|---:|---:|---:|
| ISO amd64, octets | 1 927 495 680 (`xz`) | 2 055 536 640 (`zstd-19`) | **2 059 567 104** (`zstd-19` + `.torrent`) | +6,85 % *(1,918 Gio < 2 Gio)* |
| Installation graphique (QEMU) | 121 s *(197 s v0.4)* | 92 s | **92 s** | **−24,0 %** *(−53,3 % vs v0.4)* |
| Installation chiffrée LUKS2 | 93 s *(179 s v0.4)* | 64 s | **60 s** | **−35,5 %** *(−66,5 % vs v0.4)* |
| Démarrage UEFI 4 Gio | 5,907 s | 5,451 s | **5,654 s** *(record **4,853 s** sur Vague 4)* | **−253 ms à −1,054 s** |
| Windows UEFI 4 Gio — Session (`used` / PSS graph. / prog.) | 679 / 272,2 / 317 Mio *(sans picom)* | 640 / 231,6 / 279 Mio | **633 / 226,6 / 280 Mio** *(picom actif)* | **−46 / −45,6 / −37 Mio** |
| macOS chiffré 3 Gio — Session (`used` / PSS graph. / prog.) | 549 / 272,5 / 321 Mio | 528 / 229,1 / 285 Mio | **529 / 229,7 / 285 Mio** | **−20 / −42,8 / −36 Mio** |
| Windows BIOS 1 Gio — Session / Swap | 404 Mio / 23 Mio swap | 423 Mio / 0 Mio swap | **413 Mio / 0 Mio swap** *(278 Mo prog., picom actif)* | **−23 Mio swap** |
| Windows BIOS 384 Mio — Session / Swap | 196 Mio / 82 Mio swap | 161 Mio (conn.) | **196 Mio / 35 Mio swap** *(131 Mo prog.)* | **−47 Mio swap** |

## Mémoire des bureaux (sessions Xvfb au repos, hors Xvfb)

| Profil | `0.5.0-beta.1` (`49423962575`) | `0.5.0-beta.2` (`49898062112`) | Final Vague 5 (`50513303336`) | Gain vs bêta 1 |
|---|---:|---:|---:|---:|
| **Expert** | 103,6 Mio (`106 076 Kio`) | 99,0 Mio (`101 421 Kio`) | **99,0 Mio** (`101 423 Kio`) | **−4,6 Mio (−4,4 %)** |
| **Windows 11** | 127,2 Mio (`130 281 Kio`) | 104,4 Mio (`106 906 Kio`) | **104,7 Mio** (`107 233 Kio`) | **−22,5 Mio (−17,7 %)** |
| **macOS Tahoe** | 132,2 Mio (`135 393 Kio`) | 120,1 Mio (`123 028 Kio`) | **120,8 Mio** (`123 728 Kio`) | **−11,4 Mio (−8,6 %)** |
| **Lite** *(identité inchangée)* | 77,7 Mio (`79 564 Kio`) | 74,4 Mio (`76 168 Kio`) | **74,7 Mio** (`76 449 Kio`) | **−3,0 Mio (−3,9 %)** |
| **Écran de connexion (`greeter`)** | 72–73 Mio | 66–67 Mio | **66–67 Mio** | **−6 Mio** *(−44 Mio vs v0.4)* |

## Bugs fermés et nouvelles fonctions livrées

- **Bugs inventoriés ([BUGS.md](BUGS.md))** : 19 recensés (dont 4 P0), **17 corrigés et validés en CI/QEMU** (`BUG-14` Windows 11 zéro menu GNOME + Vue des tâches dédiée, `BUG-15` anti-relance installateur + éjection ISO + entrée disque dur live, `BUG-16` Xlib natif sans `xdotool` dans `linxos-ancrage.c`, `BUG-17` index Mission Control `1/2`, `BUG-18` 15 lanceurs `.desktop` + boutons barre des tâches Windows 11, `BUG-19` codes retour `linxos-cle-secours`/`linxos-demarrage`).
- **Optimisation mémoire** : `linxos-notifyd` (C/Cairo, 0 Kio repos), `linxos-clipd` (C/Xlib, 336 Kio, opt-in), `linxos-coins` (C/Xlib, 343 Kio, opt-in), `dm-tool lock` sans `light-locker`, PipeWire/WirePlumber désactivés pour `lightdm`, `greeter` tampon unique, PNG 48×48 Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement greffons `tumblerd` + `afc.monitor`, `lxpolkit` isolé, `malloc` 256K/128K, `journald` 16M, caches Enlightenment Lite.
- **Suite native C/GTK3 à 0 Kio au repos (Vagues 2 à 5)** : **Menu Démarrer Windows 11** (`linxos-menu`, 14 Mo PSS), **Spotlight macOS Tahoe + panneau d’aperçu en direct** (`linxos-spot`, 14 Mo PSS), **Réglages rapides Windows 11** (`linxos-rapide`, 12 Mo PSS) et **Centre de notifications + Calendrier Fluent** (`linxos-rapide --notifications`, 12 Mo PSS) — **zéro coin noir sous `xrender`/picom**, repli `--rofi` préservé partout.
- **Fonctionnalités Vagues 3 à 5 + compatibilité (0 Mio au repos)** : **coins chauds Expert opt-in** (`linxos-coins`, 343 Kio PSS), **profils terminal `dev`/`cyber`/`--historique`**, **onglets Thunar par défaut**, créateur de clé USB de secours (`linxos-cle-secours`), partage local pair-à-pair QR sans cloud (`linxos-partage-local` + action Thunar), gestionnaire de démarrage graphique (`linxos-demarrage`), bascule automatique de profil réseau par SSID Wi-Fi (`80-linxos-profil-ssid`), assistant graphique `linxos-profil-sync --gui`, guide de réparation chroot (`linxos-docteur --reparer-chroot`), **15 lanceurs `.desktop`**, refonte interactive complète du site `web/index.html`, fiabilisation `depot.yml`/`iso.yml`, et paquets prêts à l'emploi (`exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, `sound-theme-freedesktop`, polices Office `fonts-liberation` / `carlito` / `caladea`).
- **Fidélité Windows 11 et macOS Tahoe (Vagues 1 à 5)** : **Windows 11 100 % sans menu GNOME** (`Super_L`/`Super_R` → Démarrer natif `linxos-menu`, `Win+Tab` → `linxos-vue-taches`, barre des tâches centrée avec filet Fluent 1 px et boutons cliquables Réglages rapides & Notifications, **4 surfaces Fluent natives C/GTK3 sans coin noir**, **fond d'écran sombre Dark Bloom automatique**), **macOS Tahoe** (**Spotlight natif C/GTK3 `linxos-spot` avec aperçu en direct + pastille couleur + titre `Spotlight`**, `rust-glass` 0.4.0 clair/sombre affichant **`Centre de contrôle`** et **`Son · 50%`**, barre transparente avec ombre de lisibilité + dock verre clair/sombre, **fond nocturne Tahoe Night automatique**, **Mission Control** `1/N`, menu logo avec *Mises à jour logicielles…*).
- **Intelligence locale & Cockpit Expert ([docs/outils-expert.md](docs/outils-expert.md))** : `linxos-calcul-mode` enrichi (pourcentages, couleurs CSS, horloges 24 villes, mots de passe `/dev/urandom`, UUID v4, dates), classement adaptatif par fréquence et fichiers récents dans `linxos-lanceur`, `linxos-assistant`, `linxos-regles-fenetres` (avec menu interactif), `85-linxos-alimentation.rules` (`udev`), snippets TOML (`Super+Maj+K`), 96 emojis (`Win+.`), routines TOML (`linxos-actions`), capture unifiée (`linxos-capture`), espaces (`linxos-espaces`), mosaïque/grille (`linxos-ancrage`), `linxos-maj`, `linxos-restaurer-fichier`, `linxos-energie`, `linxos-profil-reseau`, `linxos-profil-sync`, diagnostic complet, températures/batterie dans `linxos-taches`, génération `.torrent` + `MAGNET.txt`.
- **Pistes écartées et documentées ([DECISIONS.md](DECISIONS.md))** : `GTK_THEME=Default` sur `xfsettingsd`, retrait `fileman` dans Lite, KSM global, `LD_PRELOAD` `malloc_trim`, drop-in `systemd-binfmt` inefficace, `gvfs-fuse` (lancerait `gvfsd-fuse` en permanence).

### Historique antérieur (`0.5.0-beta.1`)

L’[ISO du commit 611db6c](https://github.com/Joss943/linxos/actions/runs/49423963703) inclut les révisions de Qogir, We10X et MacTahoe des captures. Les [mesures antérieures](AUDIT.md) sont conservées séparément. La session BIOS à 1 Gio fait partie des contrôles obligatoires. La session à 384 Mio reste un test de limite.

SHA-256 de l’image amd64 de cet essai

```text
dbad38d44ad59145205f38a6a75d8b55a87db2c27f4cd283f0aa479cf1b68d07
```

[Référence QEMU](https://github.com/Joss943/linxos/actions/runs/49346582679) et candidat, avec les mêmes scénarios. Chaque colonne décrit une exécution. Le temps de l’installation graphique est relevé toutes les 15 secondes.

| Mesure | Avant | Candidat | Écart |
|---|---:|---:|---:|
| ISO amd64, octets | 2 128 625 664 | 1 927 495 680 | −9,45 % |
| Installation graphique | 197 s | 121 s | −38,6 % |
| Installation chiffrée, moteur seul | 179 s | 93 s | −48,0 % |
| Démarrage UEFI, 4 Gio | 5,527 s | 5,907 s | +6,9 % |
| Démarrage BIOS, 384 Mio | 5,315 s | 5,511 s | +3,7 % |
| Démarrage chiffré, saisie comprise | 43,942 s | 43,579 s | −0,8 % |
| Windows UEFI, RAM utilisée / PSS des processus | 714 / 316 Mio | 679 / 317 Mio | −35 / +1 Mio |
| Windows BIOS, 1 Gio, RAM utilisée / PSS des processus | — | 404 / 273 Mio | — |
| Windows BIOS, 384 Mio, RAM utilisée / PSS des processus | 204 / 140 Mio | 196 / 131 Mio | −8 / −9 Mio |
| macOS chiffré, RAM utilisée / PSS des processus | 559 / 322 Mio | 549 / 321 Mio | −10 / −1 Mio |

Les deux scénarios d’installation dépassent la cible de 20 % de réduction sur cet essai. Le démarrage UEFI prend 0,380 s de plus. L’objectif de démarrage reste ouvert. La référence ne mesure pas les services séparément, ce qui empêche de conclure à une réduction de 15 % de la RAM du socle. Le retrait des photos facultatives et la reconstruction font gagner 388 595 712 octets par rapport au candidat 2fdfabd. L’image tient en un seul fichier sur GitHub Releases.

## Mémoire des bureaux

L’[aperçu de référence](https://github.com/Joss943/linxos/actions/runs/49141335557) arrondissait chaque processus au Mio inférieur. Les deux premières colonnes chiffrées utilisent cette méthode pour comparer les versions. La dernière additionne les Kio avant arrondi. Le serveur Xvfb est exclu des trois mesures.

| Profil | Avant, ancienne méthode | Après, ancienne méthode | Après, somme précise |
|---|---:|---:|---:|
| Expert | 99 Mio | 98 Mio | 103,6 Mio |
| Windows 11 | 136 Mio | 117 Mio | 127,2 Mio |
| macOS Tahoe | 129 Mio | 124 Mio | 132,2 Mio |
| Lite | 74 Mio | 74 Mio | 77,7 Mio |

Les valeurs de session sont sous les seuils de 180, 250 et 300 Mio en environnement virtuel. Les anciens chiffres de 220, 290 et 345 Mo ne donnent pas une base reproductible pour calculer un gain. L’objectif initial de moins de 50 Mo pour le bureau complet dans QEMU reste à démontrer. L’[audit](AUDIT.md) sépare les consommations de la session, des services et de la machine entière.

## Fonctions livrées et preuves

| Fonction | Contrôle effectué | Documentation et captures |
|---|---|---|
| [Qogir, We10X et MacTahoe](docs/icones.md) | Lecture du thème Xfce, chargement des icônes GTK et contrôle de Rofi. | [Activités](web/img/2-expert-activites.png) · [Palette](web/img/2c-expert-palette.png) · [Dock](web/img/1-expert.png) |
| Brave Origin et ArtCraft | HTML, HTTP, HTTPS, DOCX, XLSX et PPTX dans quatre profils. Ouverture des trois fenêtres dans Xvfb. | [Versions et associations](docs/applications.md) · [WordCraft](web/img/wordcraft.png) · [GridCraft](web/img/gridcraft.png) · [DeckCraft](web/img/deckcraft.png) |
| Calcul local Rust | Calcul de `2*(3+4)` et copie de `14` depuis Spotlight. | [Guide](docs/calculatrice-hors-ligne.md) · [Spotlight](web/img/6b-macos-spotlight.png) |
| Douze réglages rapides | Mesure des grilles Rofi et clic sur le douzième bouton de rust-glass sous Vulkan logiciel. | [Guide](docs/reglages-rapides.md) · [Windows](web/img/5d-windows-reglages-rapides.png) · [macOS](web/img/6i-macos-verre.png) |
| Moniteur automatique | Affichage dans Expert, masquage dans Windows et macOS, préférence manuelle et migration de l’ancien réglage. | [Test](tests/moniteur.sh) · [Bureau Expert](web/img/2-expert-activites.png) |
| Connexion GTK | Remplacement du rendu GL par Cairo dans ce processus. Sous Xvfb, 111 à 73 Mio PSS, soit 34,2 % de moins. | [Comparaison](AUDIT.md) |
| Installation | Contrôle du journal privé et de l’absence du secret fictif. Mesure des phases de copie. | [Test](tests/journal-prive.sh) · [Journal](docs/journal-installation.md) |
| Retour arrière | Panne provoquée sur une copie du disque, démarrage de l’instantané, restauration, redémarrage, contrôle du fichier personnel, de LightDM et du pare-feu. | [Protocole](docs/restauration-qemu.md) · [Test](tests/retour-qemu.sh) |
| Diagnostic local FR/EN | État, historique, ports, export privé et refus d’écraser un fichier existant. | [Guide](docs/diagnostic.md) · [Test](tests/diagnostic.sh) |

L’[aperçu des quatre sessions](https://github.com/Joss943/linxos/actions/runs/49423962575) a réussi. Le [bureau Lite avec Thunar](web/img/8-lite-fenetre.png) a été contrôlé visuellement après isolation du serveur X de test. La [galerie](web/index.html) utilise les captures de ce même essai.

## Arbitrages et limites

- Le [panneau macOS](docs/reglages-rapides.md) applique rust-glass à son propre fond. Rofi prend le relais en mode performances ou sans matériel adapté. Mizzle exigeait un environnement Wayland différent. Aucun essai comparatif ne démontre que rust-glass consomme moins.
- La suite ArtCraft apporte les présentations. Les trois outils CLI supplémentaires ont été écartés pour réduire le volume installé. Les mises à jour d’ArtCraft nécessitent encore une révision des versions et empreintes. L’ouverture des fenêtres ne prouve pas la fidélité des documents complexes.
- Lite conserve son lanceur d’origine. Les associations d’applications sont communes. Les [écarts visuels](ECARTS.md) comprennent le survol de l’ancrage Windows, l’agrandissement du dock et les résultats groupés de Spotlight. La comparaison native au pixel près reste ouverte.
- Les changements de pile réseau et de compression zram ont été écartés faute de bénéfice mesuré. Les résultats ne qualifient ni les vieux processeurs sans SSE4.2, ni les pilotes NVIDIA, ni Secure Boot sur machine physique. La couverture QEMU du système est complétée par des essais de fonctions sous Xvfb. Chaque fonction ne dispose pas encore de sa propre mesure QEMU.

## Dix prochaines actions

Les durées sont des estimations de travail pour une personne disposant du matériel requis. Elles ne préjugent d’aucun gain de performance.

| Ordre | Action et résultat attendu | Charge |
|---:|---|---:|
| 1 | Proposer aux installations antérieures un contrôle local des journaux, sans imprimer de secrets. | 1 j |
| 2 | Exécuter trois fois les deux images avec la même sonde de services et comparer les médianes. | 1 j |
| 3 | Isoler le coût de chaque étape du démarrage UEFI et tester le cache des bibliothèques. | 1 j |
| 4 | Tester la restauration depuis GRUB sur un disque chiffré, avec contrôle du dossier personnel. | 2 j |
| 5 | Vérifier les mises à jour APT et la mise à niveau des trois paquets ArtCraft sur une installation existante. | 2 j |
| 6 | Vérifier Secure Boot, NVIDIA et le repli graphique sur deux machines physiques. | 2 j |
| 7 | Tester le navigateur et la suite avec 1 Gio et un processeur sans SSE4.2. | 1 j |
| 8 | Comparer les documents DOCX, XLSX et PPTX avant et après enregistrement sur un corpus public. | 2 j |
| 9 | Confronter les captures aux bureaux natifs à échelle identique, puis prototyper le survol de l’ancrage. | 3 j |
| 10 | Mesurer sur GPU le coût du panneau et d’un dock agrandi, y compris à deux facteurs d’échelle. | 2 j |

Voir aussi les [décisions](DECISIONS.md), la [feuille de route](ROADMAP.md) et les [notes de version](CHANGELOG.md).
