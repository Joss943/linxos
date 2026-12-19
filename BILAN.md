# Bilan de la version de développement de Lynx OS

La branche `review` réunit `sprint-24h`, `sprint-interfaces` et `sprint-systeme`. La [préversion 0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1) conserve `main` et la version v0.4 en place. Le [journal](JOURNAL.md) retrace les travaux réellement effectués. Les trois missions de 24 h ne constituent pas trois campagnes de 24 h intégralement exécutées.

**Point important pour les anciennes installations.** La trace de l’ancien installateur pouvait enregistrer le mot de passe du compte et la phrase LUKS. Ne pas partager le journal. Lire les [précautions](docs/journal-installation.md). La correction couvre les nouvelles installations.

## Image et essais système — Vague 6 (`602cb6e`, branche `sprint-v6` → `review`)

Les trois validations complètes sur la vague 6 (`sprint-v6` fusionnée dans `review`, prête pour une publication `0.5.0-beta.3` sur feu vert utilisateur) sont **100 % vertes** :
- **Aperçu des quatre interfaces (Xvfb)** : [`50520076122`](https://github.com/Joss943/linxos/actions/runs/50520076122) (19 min 35 s) — **suite complète de 6 surfaces natives C/GTK3 sans aucun coin noir et à 0 Kio au repos** : **Snap Layouts visuels Windows 11 (`linxos-snap`, 8 Mo PSS, 6 schémas Fluent + Assistant d’ancrage)**, **Vue des tâches Windows 11 (`linxos-vue --windows`, 10 Mo PSS)**, **Mission Control macOS Tahoe (`linxos-vue --macos`, 11 Mo PSS, barre globale `Mission Control`)**, **Réglages rapides & Notifications/Calendrier (`linxos-rapide`, 12 Mo PSS)**, **Spotlight + aperçu en direct (`linxos-spot`, 14 Mo PSS)**, **Menu Démarrer (`linxos-menu`, 15 Mo PSS)**, + **Centre Expert** agrandi (`880×690`).
- **Construction ISO mono-fichier `zstd` niveau 19 + `.torrent`** : [`50520095184`](https://github.com/Joss943/linxos/actions/runs/50520095184) (23 min 53 s)
- **Batterie QEMU complète** : [`50522705243`](https://github.com/Joss943/linxos/actions/runs/50522705243) (24 min 47 s) — installation graphique (**106 s**), installation chiffrée (**70 s**), UEFI 4 Gio (**632 Mio**, `0 swap`, `picom` actif), BIOS 1 Gio (**442 Mio**, `0 swap`, `picom` actif), restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), macOS chiffré 3 Gio (**530 Mio**, `0 swap`).

SHA-256 de l’image `602cb6e` (`2 059 567 104` octets / 1,918 Gio, +0 octet vs Vagues 3, 4 & 5) et de son `.torrent` (`btih=fcb9b160885587b4f8b5fc3fd1596722a742a989`) :

```text
148f18b8b52f1851a09319cc746bb5816326fb56d71e5cde9f90d4da307c01c0  linxos-amd64.hybrid.iso
d62d4c8ab5b8a6241abb198df9b3700b8aeae3c0545481875f32d4c0b3a95945  linxos-amd64.hybrid.iso.torrent
```

Comparaison réelle avant (`0.5.0-beta.1`, `611db6c`, runs `49423962575` / `49423963703`) et après Vague 6 (`602cb6e`, runs `50520076122` / `50522705243`) :

| Mesure | `0.5.0-beta.1` | `0.5.0-beta.2` (Vague 2) | Final Vague 6 (`602cb6e`) | Écart vs bêta 1 |
|---|---:|---:|---:|---:|
| ISO amd64, octets | 1 927 495 680 (`xz`) | 2 055 536 640 (`zstd-19`) | **2 059 567 104** (`zstd-19` + `.torrent`) | +6,85 % *(1,918 Gio < 2 Gio)* |
| Installation graphique (QEMU) | 121 s *(197 s v0.4)* | 92 s | **106 s** *(91–92 s sur V4/V5)* | **−12 % à −25 %** |
| Installation chiffrée LUKS2 | 93 s *(179 s v0.4)* | 64 s | **70 s** *(56–60 s sur V3/V5)* | **−25 % à −40 %** |
| Démarrage UEFI 4 Gio | 5,907 s | 5,451 s | 6,192 s *(record **4,853 s** sur V4)* | *variance hôte CI* |
| Windows UEFI 4 Gio — Session (`used` / PSS graph. / prog.) | 679 / 272,2 / 317 Mio *(sans picom)* | 640 / 231,6 / 279 Mio | **632 / 227,2 / 280 Mio** *(picom actif)* | **−47 / −45,0 / −37 Mio** |
| macOS chiffré 3 Gio — Session (`used` / PSS graph. / prog.) | 549 / 272,5 / 321 Mio | 528 / 229,1 / 285 Mio | **530 / 229,4 / 285 Mio** | **−19 / −43,1 / −36 Mio** |
| Windows BIOS 1 Gio — Session / Swap | 404 Mio / 23 Mio swap | 423 Mio / 0 Mio swap | **442 Mio / 0 Mio swap** *(record 413 Mio V5)* | **−23 Mio swap** |
| Windows BIOS 384 Mio — Connexion (`used` / prog.) | 167 / 150 Mio | 161 / 129 Mio | **160 / 135 Mio** *(session 196 Mio / 35 swap V5)* | **−7 / −15 Mio** |

## Mémoire des bureaux (sessions Xvfb au repos, hors Xvfb)

| Profil | `0.5.0-beta.1` (`49423962575`) | `0.5.0-beta.2` (`49898062112`) | Final Vague 6 (`50520076122`) | Gain vs bêta 1 |
|---|---:|---:|---:|---:|
| **Expert** | 103,6 Mio (`106 076 Kio`) | 99,0 Mio (`101 421 Kio`) | **99,6 Mio** (`101 993 Kio`) | **−4,0 Mio (−3,9 %)** |
| **Windows 11** | 127,2 Mio (`130 281 Kio`) | 104,4 Mio (`106 906 Kio`) | **104,6 Mio** (`107 132 Kio`) | **−22,6 Mio (−17,8 %)** |
| **macOS Tahoe** | 132,2 Mio (`135 393 Kio`) | 120,1 Mio (`123 028 Kio`) | **121,1 Mio** (`124 050 Kio`) | **−11,1 Mio (−8,4 %)** |
| **Lite** *(identité inchangée)* | 77,7 Mio (`79 564 Kio`) | 74,4 Mio (`76 168 Kio`) | **74,4 Mio** (`76 161 Kio`) | **−3,3 Mio (−4,3 %)** |
| **Écran de connexion (`greeter`)** | 72–73 Mio | 66–67 Mio | **66–67 Mio** | **−6 Mio** *(−44 Mio vs v0.4)* |

## Bugs fermés et nouvelles fonctions livrées

- **Bugs inventoriés ([BUGS.md](BUGS.md))** : 19 recensés (dont 4 P0), **17 corrigés et validés en CI/QEMU** (`BUG-14` Windows 11 zéro menu GNOME + Vue des tâches dédiée, `BUG-15` anti-relance installateur + éjection ISO + entrée disque dur live, `BUG-16` Xlib natif sans `xdotool` dans `linxos-ancrage.c`, `BUG-17` index Mission Control `1/2`, `BUG-18` 15 lanceurs `.desktop` + boutons barre des tâches Windows 11, `BUG-19` codes retour `linxos-cle-secours`/`linxos-demarrage`).
- **Optimisation mémoire** : `linxos-notifyd` (C/Cairo, 0 Kio repos), `linxos-clipd` (C/Xlib, 329 Kio, opt-in), `linxos-coins` (C/Xlib, 346 Kio, opt-in), `dm-tool lock` sans `light-locker`, PipeWire/WirePlumber désactivés pour `lightdm`, `greeter` tampon unique, PNG 48×48 Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement greffons `tumblerd` + `afc.monitor`, `lxpolkit` isolé, `malloc` 256K/128K, `journald` 16M, caches Enlightenment Lite.
- **Suite complète de 6 surfaces natives C/GTK3 à 0 Kio au repos (Vagues 2 à 6)** : **Snap Layouts visuels 6 schémas + Assistant d’ancrage** (`linxos-snap`, **8 Mo PSS**), **Vue des tâches Windows 11** (`linxos-vue --windows`, **10 Mo PSS**), **Mission Control macOS Tahoe** (`linxos-vue --macos`, **11 Mo PSS**, barre `Mission Control`), **Réglages rapides** (`linxos-rapide`, **12 Mo PSS**), **Centre de notifications + Calendrier Fluent** (`linxos-rapide --notifications`, **12 Mo PSS**), **Spotlight + aperçu en direct** (`linxos-spot`, **14 Mo PSS**) et **Menu Démarrer Windows 11** (`linxos-menu`, **15 Mo PSS**) — **zéro coin noir partout**, repli `--rofi` préservé.
- **Fonctionnalités Vagues 3 à 6 + compatibilité (0 Mio au repos)** : **Centre Expert agrandi (`880×690`)**, **coins chauds Expert opt-in** (`linxos-coins`, 346 Kio PSS), **profils terminal `dev`/`cyber`/`--historique`**, **onglets Thunar par défaut**, créateur de clé USB de secours (`linxos-cle-secours`), partage local pair-à-pair QR sans cloud (`linxos-partage-local` + action Thunar), gestionnaire de démarrage graphique (`linxos-demarrage`), bascule automatique de profil réseau par SSID Wi-Fi (`80-linxos-profil-ssid`), assistant graphique `linxos-profil-sync --gui`, guide de réparation chroot (`linxos-docteur --reparer-chroot`), **15 lanceurs `.desktop`**, refonte interactive complète du site `web/index.html`, fiabilisation `depot.yml`/`iso.yml`, et paquets prêts à l'emploi (`exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, `sound-theme-freedesktop`, polices Office `fonts-liberation` / `carlito` / `caladea`).
- **Fidélité Windows 11 et macOS Tahoe (Vagues 1 à 6)** : **Windows 11 100 % sans menu GNOME** (5 surfaces natives C/GTK3 sans coin noir : Menu Démarrer `linxos-menu`, Réglages rapides `linxos-rapide`, Notifications + Calendrier, **Snap Layouts visuels 6 schémas + Assistant d’ancrage `linxos-snap`**, **Vue des tâches visuelle `linxos-vue`**, barre des tâches centrée avec filet Fluent 1 px, **fond Dark Bloom automatique**), **macOS Tahoe** (**Spotlight natif C/GTK3 `linxos-spot` avec aperçu en direct + pastille couleur**, **Mission Control visuel `linxos-vue --macos` avec bande Spaces et barre `Mission Control`**, `rust-glass` 0.4.0 clair/sombre affichant **`Centre de contrôle`** et **`Son · 50%`**, barre transparente avec ombre de lisibilité + dock verre clair/sombre, **fond nocturne Tahoe Night automatique**, menu logo avec *Mises à jour logicielles…*).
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
