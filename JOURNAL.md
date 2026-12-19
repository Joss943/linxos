# Journal — sprint interfaces

Branche de travail : `sprint-interfaces` (base `main` au commit `f97d554`). Aucun commit n’est poussé sur `main`.

## 2026-12-13 — prise de relais et audit

- Brief relu : interfaces Expert, Windows 11 et macOS Tahoe ; Lite reste hors intervention applicative et est contrôlée par le workflow d’aperçu.
- Références préexistantes consultées : aperçu `49141335557`, test ISO/QEMU `49139510310`, construction ISO `49142181052`. Ces exécutions sont sur `test/v0.4`, pas sur la branche `main` de départ ; elles servent de référence historique seulement.
- PSS du workflow d’aperçu : les totaux de 199 Mo (Expert), 240 Mo (Windows), 237 Mo (macOS) et 176 Mo (Lite) incluent Xvfb (100–108 Mo). Totaux recalculés hors Xvfb : 99, 136, 129 et 74 Mo. Le workflow est modifié pour publier désormais les deux mesures séparément.
- Choix d’implémentation : ajouter un mode calculatrice Rofi en Rust (sans évaluateur de commande), le réutiliser dans Spotlight et la palette Expert ; refaire le panneau de réglages rapides en tuiles 2 × 6 ; rendre le moniteur automatique par interface avec préférence manuelle persistante.
- Dépendance ajoutée : `xclip` pour remettre le résultat choisi dans le presse-papiers. Pas de service permanent, pas de Python supplémentaire.
- Validation locale : `git diff --check` passe. Cargo, rustc et QEMU ne sont pas installés sur l’hôte ; compilation, captures, intégration Rofi et test QEMU restent à exécuter sur GitHub Actions avant bilan.
- La demande ultérieure de remplacer AbiWord/Gnumeric par FreeOffice et Epiphany par Brave Origin est ajoutée au sprint système distinct, sur `sprint-systeme`; elle ne modifie pas le périmètre ni la branche de ce sprint.
- Recherche de préparation au sprint système : le `.deb` FreeOffice officiel (révision 2024.1238) annonce `167 839 604` octets (160,0 MiB) via HEAD; son EULA désigne SoftMaker comme propriétaire du logiciel. Brave annonce officiellement Brave Origin gratuit sous Linux et le paquet APT `brave-origin`; le `.deb` stable 1.101.63 fait `143 492 072` octets (136,8 MiB) via HEAD. Les économies Epiphany/AbiWord/Gnumeric et la vraie taille ISO reconstruite devront être mesurées avant adoption.
- Validation système à venir : utiliser les paquets et instructions officiels, mesurer leur impact combiné (les deux `.deb` seuls totalisent 311 331 676 octets, environ 14,6 % de l’ISO v0.4 de 2 128 625 664 octets). Aucun chiffre de taille décompressée n’est supposé.
- Une entrée XDG lançait `linxos-moniteur` sans lire la configuration. Elle est maintenant routée par `lance-moniteur-session`, qui respecte `auto/on/off`; la session Lite garde son lanceur séparé.

## 2026-12-14 00:00 +01:00 — première implémentation

- Commits locaux : `f7a8c3a` (calculatrice et intégration), `a5d8a51` (tuiles et préférence moniteur), `cc86522` (contrôles CI et PSS Xvfb séparé).
- La préférence du moniteur est désormais vérifiée aussi au lancement XDG; le test d’aperçu vérifie le comportement du profil Expert, du profil Windows et l’activation manuelle suivie du retour automatique. Ces résultats restent en attente CI.
- Le test ISO/QEMU ajoutera une vérification du binaire installé dans l’image et de `xclip`, après l’installation complète. Le test d’aperçu vérifiera le calcul Rofi et sa copie dans le presse-papiers.
- État local : `git diff --check` sans erreur; aucun outil Bash, Cargo, Rust ou QEMU n’est installé sur l’hôte. Les validations effectives sont déléguées aux workflows GitHub dès que la branche est poussée.

## 2026-12-14 — retour CI

- Aperçu run `49176075957`: compilation Rust, tests Cargo, construction des .deb et installation Debian ont réussi. L’étape de scénario UI a échoué avant les captures, avec une erreur de parsing shell provoquée par des quotes simples imbriquées autour de `2*(3+4)` dans le bloc `bash -c`.
- Correction : expression désormais entre guillemets doubles à l’intérieur du bloc. L’aperçu ajoute aussi les mesures PSS des fenêtres Spotlight et réglages rapides pendant leur affichage. Un nouveau run sera lancé.
- Construction ISO run `49176075754` : en cours à l’heure de cette note; le test QEMU d’installation complète sera déclenché dès que l’artefact ISO sera disponible.

## 14 décembre 2026 à 18 h 15 (Paris)

L’ISO 49176075754 et le test QEMU 49178050069 ont réussi avant le nouveau panneau. Les aperçus 49180710958 et 49182809110 ont révélé un échec au retour automatique du moniteur et un presse-papiers vide. Le conteneur utilise désormais un sous-processus de collecte des orphelins (tini). Le contrôle exclut les processus zombies. Le lanceur lit le filtre de Rofi à la validation au lieu de supposer un rappel à chaque frappe.

La demande ArtCraft remplace les choix bureautiques précédents. Les trois paquets natifs vérifiés occupent 354 319 164 octets téléchargés. Leurs outils CLI supplémentaires représentent 234 116 968 octets décompressés. Mesurer la variante graphique seule sur l’ISO. Le panneau rust-glass est en construction dans les exécutions 49344748744 et 49344755276.

## 14 décembre 2026 à 18 h 25 (Paris)

Branche système créée depuis 0615161. Les exécutions 49346198701 et 49346204588 construisent la variante ArtCraft et Brave Origin. La référence 49176075754 repasse dans QEMU (49346582679) avec une panne du Docteur sur un disque temporaire, sélection de l’entrée de restauration de GRUB et vérification de /home. Le nouveau diagnostic Rust utilise des lectures locales, sans service résident. La construction automatique de la branche système appelle le test de l’image du même lancement.

## 14 décembre 2026 à 18 h 27 (Paris)

Aperçu 49344224510 vert. Le calcul 2*(3+4) copie 14 et les deux panneaux font 440 px. Le fichier sans-moniteur du profil automatique se propageait à Lite au changement de session. Recalculer le choix dans la session de destination et vérifier le processus Lite. Le premier écran de connexion Windows garde Mesa et LLVM pour 111 Mio PSS, contre 73 et 72 pour les deux suivants. Tester le chemin Cairo sans initialisation GL de GTK dans le seul greeter.

## 14 décembre 2026 à 18 h 29 (Paris)

Échec 49346198701 détecté par le contrôle final de l’image. Les cinq téléchargements sont vérifiés, mais live-build ne sélectionne pas les paquets suggérés. Les inscrire dans la liste d’installation 95-linxos. Le test du verre a trouvé le processus et échoué sur la recherche du titre. Utiliser le PID et archiver la hiérarchie des fenêtres pour distinguer une erreur de titre d’une fenêtre absente.

La lecture de chroot_archives dans live-build Debian confirme la cause précise de l’absence des paquets. Seuls les noms terminés par _amd64.deb ou _all.deb sont indexés. Reconstituer le nom Debian depuis les champs vérifiés du paquet, en conservant la liste explicite pour faire échouer tôt toute future omission.

## 14 décembre 2026 à 18 h 35 (Paris)

L’artefact de test antérieur contient trois occurrences du mot de passe fictif QEMU dans le journal d’installation chiffrée. Le traçage shell développait les paramètres. Suppression du traçage, journal privé dès sa création, export des seuls marqueurs d’étape et test avant partage. Ce correctif concerne les futures images. Les anciennes installations et sauvegardes peuvent conserver des journaux sensibles.

Le test 49178050069 consacre 174 s à la copie sur environ 209 s d’installation chiffrée. Essai du décompactage parallèle de la source SquashFS avec deux travailleurs et des files bornées. Garder la copie classique pour les sources ordinaires et si moins de 512 Mio sont disponibles. Montage EFI après extraction pour préserver les attributs du système de fichiers FAT. La production de l’initrd reste inchangée pour isoler la mesure.

## 14 décembre 2026 à 18 h 38 (Paris)

Correction affinée après le test local des préférences. La session Lite est strictement identique à celle de main. Xfce n’écrit désormais le drapeau sans-moniteur qu’en cas de choix manuel. Le Centre Expert et les réglages rapides lisent le même état effectif. Les libellés tronqués du panneau Windows ont été raccourcis après inspection de la capture.

## 14 décembre 2026 à 18 h 45 (Paris)

QEMU 49346582679 vert. La référence a mis 197 s en installation graphique et 179 s en installation chiffrée, avec retour arrière réel et contrôle du pare-feu. L’aperçu 49348130976 a réussi. Le greeter Windows passe de 111 à 73 Mio PSS. Le panneau de verre s’ouvre sur Mesa logiciel à 152 Mio PSS mais les textes longs dépassent et la sixième rangée est rognée. Correction de la hauteur à 452 px, libellés courts et essai de clic sur le douzième bouton. Les trois applications ArtCraft ont ouvert une fenêtre dans 49348318494. Le contrôle des associations produisait quatre fichiers vides. Lire la sortie complète de gio avant la première ligne.

## 14 décembre 2026 à 23 h 15 (Paris)

L’aperçu 49351614318 est vert, avec les associations de six types dans les quatre sessions et un clic réussi sur la dernière tuile du panneau. L’ISO 49351614955 fait 1 130 496 secteurs. L’installation graphique et le contrôle du journal ont réussi, puis le test a tenté de suivre le lien absolu Brave sur le système hôte. Déplacer le contrôle dans la racine installée et rejouer le test sur la même ISO.

Les deux captures Lite de l’aperçu 49351614318 ont des fichiers non vides et les processus attendus, mais l’image montre uniquement le curseur sur fond noir. Isoler le serveur X de Lite et refuser les captures vides ou identiques, sans toucher à la session distribuée.

## 14 décembre 2026 à 23 h 36 (Paris)

L’aperçu 49406800955 a validé les quatre profils. Les deux captures Lite diffèrent et montrent bien la session puis Thunar. Les mesures de la session seule sont de 105,0 Mio pour Expert, 142,9 pour Windows, 132,9 pour macOS et 77,1 pour Lite. Le test QEMU 49406426186 a réussi sur l’ISO 5cdff20. Installation graphique en 122 s, restauration sur instantané avec contrôle du Docteur et du pare-feu, installation chiffrée en 84 s. Le démarrage UEFI reste plus lent et la VM de 384 Mio présente encore plusieurs échecs de services.

L’empreinte de l’image extraite correspond au SHA-256 de construction. Le README contient les captures, les tableaux Xvfb et QEMU séparés et les liens vers les essais. Les quatre onglets de la galerie locale ont été vérifiés à 320, 390, 1280 et 1920 px. La branche review réunit les trois branches de sprint sans changer main.

## 15 décembre 2026 à 00 h 06 (Paris)

Après un essai d’Adwaita, le choix final est Qogir Dark pour Expert, We10X pour Windows et MacTahoe pour macOS. Les dix cas de migration simulés localement ont réussi. L’aperçu 49412634515 a vérifié quinze chargements GTK répartis sur cinq variantes, la sélection des icônes dans Activités, la palette et Démarrer, puis les quatre sessions. Captures relues et tableaux de mémoire actualisés. La construction 49412634907 a produit l’ISO de 2fdfabd.

## 15 décembre 2026 à 00 h 30 (Paris)

Construction et tests 49412634907 réussis. L’image 2fdfabd pèse 2 316 091 392 octets. L’empreinte du fichier local correspond à celle du journal de compilation. Le retour depuis GRUB après panne et le démarrage du disque chiffré ont réussi. L’essai BIOS à 384 Mio est resté sur l’écran de connexion. Le workflow b622dd9 signale désormais une session absente à 384 Mio et impose de vérifier la session à 1 Gio. Test complémentaire 49419859158 sur la même image.

## 15 décembre 2026 à 19 h 59 (Paris)

Les essais 49423962575 et 49423963703 du commit 611db6c ont réussi. L’ISO est passée de 2 316 091 392 à 1 927 495 680 octets en conservant les quatre bureaux et la suite logicielle. La session BIOS de 1 Gio est contrôlée. Les captures et les tableaux proviennent désormais du candidat allégé. Le processus d’envoi au brouillon réutilise le fichier de la construction testée et vérifie son SHA-256 avant envoi.

## 15 décembre 2026 à 20 h 00 (Paris)

La [bêta 0.5.0-beta.1](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.1) est publique. Le tag pointe sur 611db6c. L’[envoi 49621316839](https://github.com/Joss943/linxos/actions/runs/49621316839) a repris l’ISO déjà testée. Les deux fichiers joints sont l’ISO complète et SHA256SUMS. L’empreinte de l’ISO sur GitHub correspond au journal de construction. Le téléchargement anonyme et la signature ISO 9660 ont été vérifiés. La branche main reste inchangée.

## 15–16 décembre 2026 — Sprint R&D, Polish et Optimisation RAM (`sprint-polish` → `review`)

- **Reprise sur `review` (`b94b7f5`)** : création de `linxos-notifyd` (C/Cairo, 0 Kio au repos), `linxos-clipd` (C/Xlib, 337 Kio, effacement atomique X11), conversion RGB 24 bits des fonds d’écran, bascule SquashFS `zstd-19` + générateur `.torrent`/`MAGNET.txt` (`generer-torrent.py`, plafond mono-fichier 4 Gio), mode sombre Windows/macOS/rust-glass (`af5e56d`, `1998655`, `7880298`, validés par `49637542696`, `49637537497`, `49642132374`).
- **Branche `sprint-polish` (`9c3ea3a`, `76997f9`, `d9a2e71`, `989545c`)** : audit complet et inventaire `BUGS.md`, correctifs installateur (seuil RAM 4 Go → `< 2,5 Go`, icônes bienvenue, contraste disque, vignettes fraîches), garde RAM `< 750 Mo` dans `linxos-compositeur`, extension Rust `linxos-lanceur` (snippets TOML, 96 emojis FR/EN) et `linxos-diagnostic` (`--securite`, `--disque`, `--batterie`), Cockpit Expert (Conteneurs & VM), routines `linxos-actions`, capture unifiée `linxos-capture`, `linxos-maj`, `linxos-restaurer-fichier`, `linxos-profil-reseau`, `linxos-energie`, `linxos-profil-sync`, capteurs température/batterie dans `linxos-taches`.
- **Passe 3 d’optimisation RAM (`080d58d`)** : suppression `light-locker` au profit de `dm-tool lock`, `ConditionUser=!lightdm` sur PipeWire/WirePlumber, tampon unique dans `greeter`, pré-rendu PNG 48×48 Corbeille We10X (retire `librsvg-2.so` de `xfdesktop`), détournement greffons `tumblerd` désactivés et `afc.monitor`, `GTK_THEME=Default` isolé sur `lxpolkit`, `MALLOC_MMAP_THRESHOLD_=262144` / `MALLOC_TRIM_THRESHOLD_=131072`, `vm.vfs_cache_pressure=100`, `journald` 16M, caches Enlightenment Lite.
- **Validation finale 100 % verte (`621fe71`)** : correction `HOME` absent sous systemd (`BUG-12`, attrapé par `49655210827`) et ajout des tests `env -u HOME`. Les trois workflows sur `621fe71` sont verts : `apercu.yml` [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940) (Expert 98,3 Mio, Windows 104,9 Mio, macOS 121,4 Mio, Lite 74,5 Mio, greeter 66–67 Mio), `iso.yml` [`49659140375`](https://github.com/Joss943/linxos/actions/runs/49659140375) (2 055 536 640 octets + `.torrent`), `test-iso.yml` [`49663364476`](https://github.com/Joss943/linxos/actions/runs/49663364476) (install 91 s / 71 s chiffrée, UEFI 4G 631 Mio utilisés / 231,6 Mio PSS avec `picom` actif, macOS chiffré 527 Mio utilisés / 234,8 Mio PSS, restauration Btrfs verte). Fusion dans `review` sans toucher `main`.

## 16 décembre 2026 — Vague 2 : intelligence locale, fidélité Windows 11 / macOS Tahoe et optimisation (`sprint-v2` → `review`)

- **Intelligence locale hors ligne (`03173ab`)** : extension de `linxos-calcul-mode` (pourcentages naturels, couleurs `#hex`/`rgb`/`hsl`, horloges mondiales 24 villes, générateur cryptographique mots de passe `/dev/urandom` & UUID v4, décalages de dates & semaine ISO + tests unitaires Rust), `liste intelligents` (classement adaptatif par fréquence) et `recents` dans `linxos-lanceur`, assistant système proactif `linxos-assistant`, règles TOML de placement de fenêtres `linxos-regles-fenetres`, règle `udev` secteur/batterie `85-linxos-alimentation.rules` (opt-in), action Thunar « Copier le chemin ».
- **Fidélité Windows 11 et macOS Tahoe (`9954a90`, `d66511a`, `d681bdc`, `55665df`)** : création du panneau natif C/GTK3 `linxos-rapide` (`Win+A`, 0 Kio repos / 12 Mo PSS ouvert, grille Fluent 3×3 clair/sombre, curseurs volume/luminosité, barre batterie/énergie, `setlocale(LC_NUMERIC, "C")`, coins 12 px adaptatifs), vue **Récents ›** locale (`Alt+3`) et calculs inline dans le menu Démarrer, Snap Layouts `Win+Z` 2 colonnes Fluent, `rust-glass` 0.4.0 clair lumineux + pied batterie/énergie, barre supérieure Tahoe transparente + dock verre clair/sombre, `linxos-mission-control` (`Ctrl+Haut`), entrée *Mises à jour logicielles…* dans `pomme.menu`.
- **CI et validation complète 100 % verte (`55665df` / `4a24e5f`)** : passage de `apercu.yml` sur `public.ecr.aws/docker/library/rust:1-trixie` (élimine les 429 Docker Hub) et exécution automatique de `cargo test --offline` sur `linxos-lanceur`. Les trois workflows sont verts :
  - `apercu.yml` [`49898062112`](https://github.com/Joss943/linxos/actions/runs/49898062112) (18 min 55 s) : Expert **99,0 Mio**, Windows 11 **104,4 Mio** (−17,9 %), macOS Tahoe **120,1 Mio** (−9,2 %), Lite **74,4 Mio** (−4,3 %), `linxos-rapide` 440 px / 12 Mo PSS, captures visuelles vérifiées clair/sombre.
  - `iso.yml` [`49896949334`](https://github.com/Joss943/linxos/actions/runs/49896949334) (17 min 07 s) : **2 055 536 640 octets** (1,914 Gio, +0 octet), SHA-256 `4f1b57c731c9d36e8146236cebc2faedb015098c180b5ffda1c5ab3fc22493df`, `.torrent` `btih=71a770702245648b9be0a77d02aa955f82ddba2a`.
  - `test-iso.yml` [`49900600504`](https://github.com/Joss943/linxos/actions/runs/49900600504) (23 min 39 s) : install graphique **92 s**, chiffrée **64 s**, démarrage UEFI **5,451 s** (−7,7 % vs bêta 1), UEFI 4 Gio **640 Mio utilisés / 231,6 Mio PSS** (`picom` actif), macOS chiffré **528 Mio utilisés / 234,6 Mio PSS**, BIOS 1 Gio **0 Mio swap**, restauration Btrfs + `diagnostic.sh` 100 % verts. Fusion dans `review` (jamais sur `main`).

## 16 décembre 2026 à 22 h 26 (Paris) — Publication de 0.5.0 bêta 2

- **Publication publique [`0.5.0-beta.2`](https://github.com/Joss943/linxos/releases/tag/0.5.0-beta.2)** sur autorisation explicite de l’utilisateur (tag pointant sur `55665df47a361f48bcc51c66c6dc5b00e845eb40`, branche `main` intacte).
- L’[envoi serveur `49920091917`](https://github.com/Joss943/linxos/actions/runs/49920091917) (2 min 57 s) a vérifié la provenance (`iso.yml` `49896949334` + `test-iso.yml` `49900600504`), contrôlé le SHA-256 exact de l’ISO (`4f1b57c731c9d36e8146236cebc2faedb015098c180b5ffda1c5ab3fc22493df`), régénéré le `.torrent` avec WebSeed BEP-19 vers GitHub Releases (`d841714d107abb00a9ceb1c7a767dd0e1846c008aafd2e99932ba4aa58b2405b`, `btih=71a770702245648b9be0a77d02aa955f82ddba2a`) et joint les quatre fichiers (`linxos-amd64.hybrid.iso`, `linxos-amd64.hybrid.iso.torrent`, `SHA256SUMS`, `MAGNET.txt`).
- Téléchargement anonyme vérifié en HTTP (`302 → 200 OK`, `Content-Length: 2055536640`).

## 19 décembre 2026 — Vague 3 : correctifs terrain (installateur, Windows 11 sans menu GNOME), Xlib natif, outils complets, fonds sombres et compatibilité (`sprint-v3` → `review`)

- **Correctif P0 anti-relance installateur (`d82ae28`)** : drapeau `/run/linxos-installe-ok` arrêtant la boucle `session-installation`, éjection `/dev/sr*` au redémarrage + hook systemd `linxos-eject-live` (purgé de la cible installée), entrée « Démarrer Lynx OS déjà installé (disque dur) » dans GRUB et Syslinux live, pré-copie de la barre exacte et des marqueurs de session dans `installer-systeme`.
- **Correctif P0 Windows 11 100 % sans menu GNOME (`af001a0`)** : `session-init` respecte désormais le profil (`Super_L`/`Super_R` → `linxos-demarrer`), garde-fou dur dans `linxos-activites`, nouvelle **Vue des tâches Windows 11** dédiée (`linxos-vue-taches`, `Win+Tab`), ajout des boutons cliquables Réglages rapides (`Win+A`) et Notifications (`Win+N`) directement dans la barre des tâches Windows 11, correction `linxos-notifications` et `linxos-capture`.
- **Outils complétés & 15 lanceurs `.desktop` (`506443c`, `a47a904`)** : création de `linxos-cle-secours`, `linxos-partage-local` (QR code LAN sans cloud + menu clic droit Thunar), `linxos-demarrage` (gestionnaire d’autostart GUI), `80-linxos-profil-ssid` (bascule profil réseau par SSID Wi-Fi), `linxos-profil-sync --gui`, `linxos-docteur --reparer-chroot`, boutons dans le Cockpit Expert et 15 fichiers `.desktop` rendant chaque outil visible et recherchable dans les 4 interfaces.
- **Polish Vague 3.5 (`48eb2c6`, `f29fc63`)** : remplacement total de `xdotool` (absent de l’ISO) par des commandes Xlib natives en C dans `linxos-ancrage.c` (`toutes-fenetres`, `activer`, `envoyer-bureau`) pour `linxos-vue-taches`, `linxos-mission-control` (index bureau corrigé `1/2` + fenêtres ouvertes) et `linxos-regles-fenetres` (avec menu interactif) ; fonds d’écran sombres dédiés `linxos-windows-sombre.svg` (Dark Bloom) et `linxos-macos-sombre.svg` (Tahoe Night) basculés automatiquement ; ajout de `exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, `sound-theme-freedesktop` et polices Office compatibles (`fonts-liberation`, `carlito`, `caladea`).
- **Validation complète 100 % verte (`f29fc63`)** :
  - `apercu.yml` [`50493543224`](https://github.com/Joss943/linxos/actions/runs/50493543224) (16 min 29 s) : Expert **99,6 Mio**, Windows 11 **104,5 Mio**, macOS Tahoe **120,5 Mio**, Lite **74,4 Mio**, garde-fous Windows 11 sans menu GNOME + Xlib natif + 15 `.desktop` verts.
  - `iso.yml` [`50493562206`](https://github.com/Joss943/linxos/actions/runs/50493562206) (17 min 20 s) : **2 059 567 104 octets** (1,918 Gio, toujours < 2 Gio), SHA-256 `95d56fa9e301812e9e1fd3103e29d7e494bfa6e7724ac4a7c14d6ddc16baab8b`, `.torrent` `btih=25df5aa2443251902f8ec30f258acbd6bc280f2b`.
  - `test-iso.yml` [`50495941978`](https://github.com/Joss943/linxos/actions/runs/50495941978) (21 min 27 s) : install graphique **92 s**, chiffrée **56 s** (nouveau record), démarrage UEFI **5,088 s** (−13,9 % vs bêta 1), UEFI 4 Gio **633 Mio utilisés / 225,0 Mio PSS** (`picom` actif), macOS chiffré **531 Mio utilisés / 229,4 Mio PSS**, BIOS 1 Gio **423 Mio / 0 Mio swap**, purge installateur + pré-application Windows 11 + restauration Btrfs + `diagnostic.sh` 100 % verts. Fusion dans `review` (jamais sur `main`, publication release en attente d’autorisation explicite).
- **19 décembre 2026 — Vague 4 (`sprint-v4` → `review`) : Centre de notifications & Calendrier Fluent C/GTK3, finitions CSS, `Centre de contrôle` macOS et coins chauds Expert** :
  - `5859bb1` : extension native C/GTK3 `linxos-rapide --notifications` dans `linxos-rapide-win.c` (deux cartes Fluent flottantes clair/sombre : Notifications + Ne pas déranger + *Tout effacer* et `GtkCalendar` interactif, 0 Kio repos / 12 Mo PSS ouvert, zéro coin noir) ; affichage du SSID Wi-Fi connecté (`LINXOS_RAPIDE_WIFI`) sur Windows 11 et remplacement de `Son · ?` par `Son · 50%` dans `linxos-reglages-rapides`.
  - `363b323` : ajout de `css_panneau()` dans `linxos-interface` (filet supérieur 1 px + pilules de survol Windows 11, ombre de lisibilité barre transparente macOS + pilules dock macOS/Expert), activation des onglets natifs Thunar par défaut, et création de `linxos-verre.desktop` (`NoDisplay=true`, `StartupWMClass=linxos-verre`, `Name=Centre de contrôle`) pour la barre globale macOS.
  - `f62a648` : ajout des coins chauds Expert C/Xlib pur opt-in (`paquets/sources/linxos-coins-chauds.c` → `/usr/libexec/linxos/linxos-coins`, 341 Kio PSS activé / 0 Kio par défaut, ignore plein écran, rechargement `SIGHUP`), `linxos-coins-chauds` intégré dans le Centre Expert et la palette, enrichissement de `linxos-terminal-profils` (`dev`, `cyber`, `--historique`, `--help`), et tests de non-régression dans `tests/diagnostic.sh` et `.github/workflows/apercu.yml`.
  - **Validations CI & QEMU Vague 4 (100 % vertes sur `f62a648`)** :
    - `apercu.yml` [`50500246286`](https://github.com/Joss943/linxos/actions/runs/50500246286) (16 min 57 s) : Expert **99,1 Mio** (`101 444 Kio`), Windows 11 **103,4 Mio** (`105 925 Kio`, **−18,7 % vs bêta 1**), macOS Tahoe **121,2 Mio** (`124 102 Kio`), Lite **74,5 Mio** (`76 325 Kio`, intacte), `linxos-coins` **341 Kio**, `linxos-rapide --notifications` **404 px / 12 Mo PSS**, captures `5s`/`5u`/`6i` contrôlées visuellement (zéro coin noir, `Centre de contrôle` + `Son · 50%`).
    - `iso.yml` [`50500268043`](https://github.com/Joss943/linxos/actions/runs/50500268043) (18 min 57 s) : **`2 059 567 104` octets** (1,918 Gio, +0 octet vs Vague 3, `< 2 Gio`), SHA-256 `1000234ac7ba2e7efdbcc953021307a77794bc20ff35bb8697f2521bf501fa3a`, `btih=03991abd50a366f4bf8a2a6e9a00efc6c2329400`.
    - `test-iso.yml` [`50502334704`](https://github.com/Joss943/linxos/actions/runs/50502334704) (23 min 20 s) : install graphique **91 s**, chiffrée **65 s**, **démarrage UEFI record sous 5 s en `4,853 s`** (−17,8 % vs bêta 1, BIOS 384 Mio `4,777 s`, BIOS 1 Gio `5,169 s`), **UEFI 4 Gio record à `625 Mio` utilisés / `226,7 Mio` PSS** (`picom` actif, −54 Mio vs bêta 1), macOS chiffré **529 Mio utilisés / 229,0 Mio PSS**, BIOS 1 Gio **433 Mio / 0 Mio swap**, restauration Btrfs + `diagnostic.sh` + pare-feu + AppArmor 100 % verts. Mise à jour des captures/docs et fusion fast-forward dans `review` (sans toucher `main` ni publier de release sans accord utilisateur).
- **19 décembre 2026 — Vague 5 (`sprint-v5` → `review`) : Menu Démarrer Windows 11 & Spotlight macOS Tahoe natifs C/GTK3, refonte complète du site `web/index.html`** :
  - `2e70b0d` : création du Menu Démarrer Windows 11 natif C/GTK3 (`paquets/sources/linxos-menu-win.c` → `/usr/libexec/linxos/linxos-menu`, 0 Kio repos / **14 Mo PSS** ouvert, **zéro coin noir**, recherche + calcul en direct, grille Épinglé 6×3, section *Récents · 100 % local*, bascule interne *Toutes les applications* `Alt+2`, menu *Alimentation* Fluent `Alt+1`, repli `--rofi`).
  - `4af809a` : création du Spotlight macOS Tahoe natif C/GTK3 avec panneau d’aperçu latéral en direct (`paquets/sources/linxos-spot-mac.c` → `/usr/libexec/linxos/linxos-spot`, 0 Kio repos / **14 Mo PSS** ouvert, **zéro coin noir**, résultats groupés, calcul en direct + pastille couleur `#hex` live, icône 64 px d’application, miniatures images & extraits texte pour les fichiers, repli `--rofi`).
  - `0fb982d` & `9b38368` : intégration `build-debs.sh`, tests `diagnostic.sh` / `apercu.yml`, fiabilisation `depot.yml` (miroir ECR + cache Rust) et `iso.yml` (branches `sprint-*`), puis polish post-inspection visuelle (`StartupWMClass=linxos-spot` affichant **`Spotlight`** dans la barre macOS, opacité 99 %, sous-titres propres sans mots-clés bruts).
  - **Validations CI & QEMU Vague 5 (100 % vertes sur `9b38368`)** :
    - `apercu.yml` [`50513303336`](https://github.com/Joss943/linxos/actions/runs/50513303336) (16 min 45 s) : Expert **99,0 Mio**, Windows 11 **104,7 Mio** (−17,7 %), macOS Tahoe **120,8 Mio** (−8,6 %), Lite **74,7 Mio** (intacte), `linxos-menu` **14 Mo PSS**, `linxos-spot` **14 Mo PSS**, captures `5`/`5q`/`5b`/`5c`/`5j`/`6b`/`6l` vérifiées visuellement (zéro coin noir, barre `Spotlight`, pastille `#38a3f0` live).
    - `iso.yml` [`50513327160`](https://github.com/Joss943/linxos/actions/runs/50513327160) (22 min 23 s) : **`2 059 567 104` octets** (1,918 Gio, +0 octet vs Vagues 3 & 4, `< 2 Gio`), SHA-256 `60877697b7b5d43074892038d9fa45bd181fa02e8c2ccf3812592ff5847c867e`, `btih=e44a72324fa0ccc04f685ca5a87dfdc6d6e65ea4`.
    - `test-iso.yml` [`50515887773`](https://github.com/Joss943/linxos/actions/runs/50515887773) (22 min 40 s) : install graphique **92 s**, chiffrée **60 s**, UEFI 4 Gio **633 Mio / 0 swap** (`picom` actif), **record BIOS 1 Gio `413 Mio` / `0 swap`** (`picom` actif), **session BIOS 384 Mio ouverte à `196 Mio` / `35 Mio` swap** (−47 Mio swap vs bêta 1), macOS chiffré **529 Mio / 0 swap**, restauration Btrfs + `diagnostic.sh` + pare-feu + AppArmor 100 % verts. Refonte interactive complète de `web/index.html`, mise à jour documentaire et fusion fast-forward dans `origin/review` (sans toucher `main`).
