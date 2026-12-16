# Bilan de la version de développement de Lynx OS

La branche `review` réunit `sprint-24h`, `sprint-interfaces` et `sprint-systeme`. La [préversion 0.5.0 bêta 1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1) conserve `main` et la version v0.4 en place. Le [journal](JOURNAL.md) retrace les travaux réellement effectués. Les trois missions de 24 h ne constituent pas trois campagnes de 24 h intégralement exécutées.

**Point important pour les anciennes installations.** La trace de l’ancien installateur pouvait enregistrer le mot de passe du compte et la phrase LUKS. Ne pas partager le journal. Lire les [précautions](docs/journal-installation.md). La correction couvre les nouvelles installations.

## Image et essais système — Vague 2 (`55665df` / `4a24e5f`, branche `sprint-v2` → `review`)

Les trois validations complètes sur la vague 2 (`sprint-v2` fusionnée dans `review`) sont **100 % vertes** :
- **Aperçu des quatre interfaces (Xvfb)** : [`49898062112`](https://github.com/Joss943/linxos/actions/runs/49898062112) (18 min 55 s) — inclut `cargo test --offline` sur `linxos-lanceur` et `linxos-diagnostic`, et la mesure du nouveau panneau Windows 11 natif C/GTK3 `linxos-rapide` (440 px, 12 Mo PSS).
- **Construction ISO mono-fichier `zstd` niveau 19 + `.torrent`** : [`49896949334`](https://github.com/Joss943/linxos/actions/runs/49896949334) (17 min 07 s)
- **Batterie QEMU complète** : [`49900600504`](https://github.com/Joss943/linxos/actions/runs/49900600504) (23 min 39 s) — installation graphique, UEFI 4 Gio, BIOS 1 Gio, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), installation chiffrée macOS 3 Gio.

SHA-256 de l’image `55665df` (`2 055 536 640` octets / 1,914 Gio) et de son `.torrent` (`btih=71a770702245648b9be0a77d02aa955f82ddba2a`) :

```text
4f1b57c731c9d36e8146236cebc2faedb015098c180b5ffda1c5ab3fc22493df  linxos-amd64.hybrid.iso
587826e4c5de2461b013608acf245e73c2c93e755f6f0d699e456d2fd28ee219  linxos-amd64.hybrid.iso.torrent
```

Comparaison réelle avant (`0.5.0-beta.1`, `611db6c`, runs `49423962575` / `49423963703`) et après Vague 2 (`55665df`/`4a24e5f`, runs `49898062112` / `49900600504`) :

| Mesure | `0.5.0-beta.1` | Vague 1 (`621fe71`) | Final Vague 2 (`55665df`) | Écart vs bêta 1 |
|---|---:|---:|---:|---:|
| ISO amd64, octets | 1 927 495 680 (`xz`) | 2 055 536 640 (`zstd-19`) | **2 055 536 640** (`zstd-19` + `.torrent`) | +6,64 % *(1,914 Gio < 2 Gio)* |
| Installation graphique (QEMU) | 121 s *(197 s v0.4)* | 91 s | **92 s** | **−24,0 %** *(−53,3 % vs v0.4)* |
| Installation chiffrée LUKS2 | 93 s *(179 s v0.4)* | 71 s | **64 s** | **−31,2 %** *(−64,2 % vs v0.4)* |
| Démarrage UEFI 4 Gio | 5,907 s | 6,052 s *(5,407 s)* | **5,451 s** | **−456 ms (−7,7 %)** |
| Windows UEFI 4 Gio — Session (`used` / PSS graph. / prog.) | 679 / 272,2 / 317 Mio *(sans picom)* | 631 / 231,6 / 279 Mio | **640 / 231,6 / 279 Mio** *(picom actif)* | **−39 / −40,6 / −38 Mio** |
| macOS chiffré 3 Gio — Session (`used` / PSS graph. / prog.) | 549 / 272,5 / 321 Mio | 527 / 234,8 / 285 Mio | **528 / 234,6 / 285 Mio** | **−21 / −37,9 / −36 Mio** |
| Windows BIOS 1 Gio — Session / Swap | 404 Mio / 23 Mio swap | 441 Mio / 0 Mio swap | **423 Mio / 0 Mio swap** *(279 Mo prog., picom actif)* | **−23 Mio swap** |
| Windows BIOS 384 Mio — Connexion (`used` / prog.) | 167 / 150 Mio | 161 / 135 Mio | **161 / 129 Mio** | **−6 / −21 Mio** |

## Mémoire des bureaux (sessions Xvfb au repos, hors Xvfb)

| Profil | `0.5.0-beta.1` (`49423962575`) | Vague 1 (`49659182940`) | Final Vague 2 (`49898062112`) | Gain vs bêta 1 |
|---|---:|---:|---:|---:|
| **Expert** | 103,6 Mio (`106 076 Kio`) | 98,3 Mio (`100 609 Kio`) | **99,0 Mio** (`101 421 Kio`) | **−4,6 Mio (−4,4 %)** |
| **Windows 11** | 127,2 Mio (`130 281 Kio`) | 104,9 Mio (`107 373 Kio`) | **104,4 Mio** (`106 906 Kio`) | **−22,8 Mio (−17,9 %)** |
| **macOS Tahoe** | 132,2 Mio (`135 393 Kio`) | 121,4 Mio (`124 269 Kio`) | **120,1 Mio** (`123 028 Kio`) | **−12,1 Mio (−9,2 %)** |
| **Lite** *(identité inchangée)* | 77,7 Mio (`79 564 Kio`) | 74,5 Mio (`76 258 Kio`) | **74,4 Mio** (`76 168 Kio`) | **−3,3 Mio (−4,3 %)** |
| **Écran de connexion (`greeter`)** | 72–73 Mio | 66–67 Mio | **66–67 Mio** | **−6 Mio** *(−44 Mio vs v0.4)* |

## Bugs fermés et nouvelles fonctions livrées

- **Bugs inventoriés ([BUGS.md](BUGS.md))** : 11 recensés, **10 corrigés et validés en CI/QEMU** + correctifs vague 2 (nommage binaire `linxos-rapide` ≤ 15 car., `setlocale(LC_NUMERIC, "C")` pour le volume en locale FR, visibilité *Mises à jour logicielles…* dans `pomme.menu`, miroir `public.ecr.aws` en CI).
- **Optimisation mémoire** : `linxos-notifyd` (C/Cairo, 0 Kio repos), `linxos-clipd` (C/Xlib, 339 Kio, opt-in), `dm-tool lock` sans `light-locker`, PipeWire/WirePlumber désactivés pour `lightdm`, `greeter` tampon unique, PNG 48×48 Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement greffons `tumblerd` + `afc.monitor`, `lxpolkit` isolé, `malloc` 256K/128K, `journald` 16M, caches Enlightenment Lite.
- **Intelligence locale hors ligne (Vague 2)** : `linxos-calcul-mode` enrichi (pourcentages naturels, couleurs CSS `#hex`/`rgb`/`hsl`, horloges mondiales 24 villes, générateur cryptographique mots de passe `/dev/urandom` & UUID v4, décalages de dates & semaine ISO), classement adaptatif par fréquence (`liste intelligents`) et fichiers récents (`recents`) dans `linxos-lanceur`, assistant système proactif `linxos-assistant` (0 Mo repos), règles TOML de placement de fenêtres `linxos-regles-fenetres`, bascule énergie secteur/batterie sans démon via `udev` (`85-linxos-alimentation.rules`), action Thunar « Copier le chemin ».
- **Fidélité Windows 11 et macOS Tahoe (Vagues 1 & 2)** : panneau natif C/GTK3 **`linxos-rapide`** (`Win+A`, 12 Mo PSS ouvert / 0 Kio repos, tuiles 3×3 Fluent bleu `#0067c0`/`#4cc2ff`, curseurs volume/luminosité, barre énergie, coins 12 px), menu Démarrer avec vue **Récents ›** locale (`Alt+3`) et calculs inline, Snap Layouts `Win+Z` en grille 2 colonnes Fluent, Centre de notifications (`Win+N`), `rust-glass` 0.4.0 clair lumineux + sombre avec curseurs et pied batterie/énergie, barre Tahoe transparente + dock verre clair/sombre, **Mission Control** (`Ctrl+Haut`), menu logo *Mises à jour logicielles…*.
- **Fonctionnalités avancées et Cockpit Expert ([docs/outils-expert.md](docs/outils-expert.md))** : snippets TOML (`Super+Maj+K`), 96 emojis (`Win+.`), routines TOML (`linxos-actions`), capture unifiée (`linxos-capture`), espaces de travail (`linxos-espaces`), mosaïque/grille (`linxos-ancrage`), Cockpit Expert (sécurité, profils réseau `linxos-profil-reseau`, Conteneurs & VM), `linxos-maj`, `linxos-restaurer-fichier`, `linxos-energie`, `linxos-profil-sync`, diagnostic `--securite`/`--disque`/`--batterie`/`--materiel`, températures/batterie dans `linxos-taches`, génération `.torrent` + `MAGNET.txt`.
- **Pistes écartées et documentées ([DECISIONS.md](DECISIONS.md))** : `GTK_THEME=Default` sur `xfsettingsd`, retrait `fileman` dans Lite, KSM global, `LD_PRELOAD` `malloc_trim`, drop-in `systemd-binfmt` inefficace.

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
