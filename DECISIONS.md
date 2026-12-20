# Décisions — sprint interfaces

## Périmètre et méthode

- **Base** : `main` à `f97d554`; toutes les modifications sur `sprint-interfaces`. La branche `review` sera créée après les validations, sans fusion vers `main`.
- **Lite** : aucun changement de thème, disposition, lanceur ou raccourci. Le workflow existant lance Enlightenment Lite et vérifie sa capture et sa mesure de processus ; on conserve ce contrôle.
- **Mesures** : utiliser PSS par processus. Exclure le processus artificiel `Xvfb` des totaux de session et publier séparément le total avec serveur, car Xvfb ajoute environ 100 Mo au rapport CI. Ne pas comparer PSS avec le champ `used` de `free -m`.
- **Fidélité** : ne pas déclarer une interface « au pixel près » sans capture de l’OS d’origine dans les mêmes conditions. Les sources HIG et les captures Lynx seules ne suffisent pas à prouver la parité.

## Calculatrice

- Parseur Rust autonome, bibliothèque standard uniquement : `+ - * / % ^`, parenthèses, signe unaire, décimales point/virgule, `pi` et `e`.
- Refuser l’infini, NaN, la division par zéro, les entrées mal formées et les expressions de plus de 256 octets. Aucun passage par `sh`, `eval`, Python ou un service réseau.
- Rofi renvoie un index et le texte du filtre. Une saisie libre passe au parseur Rust sur Entrée, puis le résultat est copié avec `xclip`. La commande est accessible depuis le Spotlight macOS et la palette Expert.
- **Alternative écartée** : `bc` / `eval` / service Python. Ils ajoutent un interpréteur ou un démon au chemin de calcul ; le parseur Rust évite l’exécution de code.

## Réglages rapides

- Recomposer les 12 actions existantes en grille 2 colonnes × 6 lignes, largeur 440 px, sans nouveau moteur ni dépendance. Préserver l’ordre des entrées afin de ne pas casser les raccourcis d’index internes.
- Cette étape rapproche la géométrie des tuiles Windows/macOS, mais n’ajoute pas de curseurs dédiés pour volume et luminosité. L’interface ne prétendra pas être une reproduction complète du Centre de contrôle Windows ou macOS.

## Moniteur de bureau

- Valeur automatique au premier usage : affiché pour Expert, masqué pour Windows et macOS afin de réduire le bruit visuel et les processus de ces deux profils.
- `~/.config/linxos/moniteur-preference` persiste `auto`, `on` ou `off`. Les commandes existantes `--moniteur on|off|bascule` restent manuelles et persistantes. `--moniteur auto` rétablit le choix du profil.
- L’entrée XDG de session passe par un court lanceur de profil qui respecte ce choix, au lieu de démarrer toujours le processus. La session Lite continue son démarrage actuel par son script propre.
- Migration : si une ancienne configuration possède déjà `sans-moniteur` sans préférence, considérer ce fichier comme le choix manuel `off`. Si aucun état n’existe, écrire `auto` avant d’appliquer le profil, afin que le masquage automatique Windows/macOS ne soit pas pris à tort pour un choix manuel.
- Le démarrage de Lite n’appelle pas cette nouvelle sélection de profil ; aucun changement visuel Lite n’est demandé.

## Écarts et nouveautés OS

- Tahoe 26 a remplacé Launchpad par une nouvelle expérience Apps dans macOS ; le brief demandant à la fois Tahoe exact et un Launchpad paginé est contradictoire. Garder la grille d’applications Lynx comme option de valeur, mais ne pas la présenter comme une reproduction fidèle de Tahoe.
- Le verre à l’échelle de toute la session, le dock agrandi, les résultats Spotlight groupés/aperçus, Mission Control et le Snap Layout flyout au survol sont reportés faute de comparaison native côte à côte et de tests de comportement suffisants. Voir `ECARTS.md`.

## Rendu macOS et applications

Le centre de contrôle utilise rust-glass à la demande. Mizzle exige un compositeur Wayland avec layer-shell. Le maintien de X11 permet de garder les raccourcis et les anciens pilotes. La comparaison de mémoire entre Mizzle et rust-glass reste ouverte.

La demande finale retient WordCraft, GridCraft et DeckCraft en version Linux native, avec Brave Origin sur les quatre profils. Les variantes web nécessiteraient un hébergement local et compliqueraient l’ouverture depuis le gestionnaire de fichiers. Les versions et les limites sont décrites dans [Applications](docs/applications.md).

## Installation et confidentialité

Les traces détaillées de Bash exposaient les valeurs développées des commandes, y compris les secrets utilisés par le chiffrement et la création du compte. Le journal conserve la sortie normale des programmes et des marqueurs de durée. Désactiver le traçage sur l’ensemble de l’installation couvre aussi les futurs appels impliquant un secret. Le fichier est privé et les tests n’exportent que les durées filtrées. Voir le [manuel Bash, option -x](https://man7.org/linux/man-pages/man1/bash.1.html).

Sur une source SquashFS montée directement, tester [unsquashfs](https://manpages.debian.org/trixie/squashfs-tools/unsquashfs.1.en.html) avec erreurs strictes et conservation des attributs étendus. Une erreur pendant l’extraction arrête l’installation. Éviter de mélanger les résultats de deux copies après une défaillance. Le chemin traditionnel reste sélectionné avant la copie si les conditions ne sont pas réunies. Les pilotes, Secure Boot, la disposition Btrfs et la génération des instantanés sont conservés.

## Thèmes d’icônes

Le [choix par profil](docs/icones.md) suit les demandes les plus récentes. Qogir Dark partage les icônes d’applications de Qogir, les pictogrammes sombres de We10X suivent le réglage de Windows et les deux variantes MacTahoe restent utilisées. Les trois sources sont fixées à une révision précise. Les icônes s’installent à la construction et ne nécessitent aucun processus permanent. Le démarrage et le thème de Lite restent inchangés.

## Publication en un fichier

L’ISO précédente mesurait 2 316 091 392 octets, au-dessus de la [limite de GitHub Releases](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases#storage-and-bandwidth-quotas). La construction s’arrête désormais si le fichier atteint 2 Gio. Le [filtre de construction](config/hooks/normal/0510-linxos-fonds.hook.chroot) enlève les quinze fichiers de fond d’écran Enlightenment de plus de 8 Mio, soit 391 633 671 octets avant compression dans la version inspectée. Les huit plus petits restent disponibles.

Le profil Lite utilise déjà le fond Lynx. Son script reste identique. Pour retrouver les photos facultatives après installation, utiliser `sudo apt install --reinstall enlightenment-data` avec une connexion réseau. Aucun filtre permanent ne bloque ces fichiers. Wine 32 et 64 bits, les micrologiciels, les applications et les thèmes sont conservés.

## Sprint R&D, Polish et Optimisation RAM (`sprint-polish` → `review`)

### Notifications et presse-papiers en C pur (0 Mo au repos)

- **Choix** : remplacer `xfce4-notifyd` (~16 Mo PSS permanents) par **`linxos-notifyd`** (`paquets/sources/linxos-notifyd.c`, C + `gio-2.0` + `cairo-xlib`, sans GTK ni Pango), activé via D-Bus et s’arrêtant automatiquement après 15 s d’inactivité (**0 Kio au repos**, ~3,6 Mio actif). Remplacer `xfce4-clipman` (~12 Mo) par **`linxos-clipd`** (`paquets/sources/linxos-clipd.c`, Xlib pure, **~336 Kio PSS**, opt-in, stockage RAM `tmpfs` uniquement).
- **Alternatives écartées** : `dunst` (dépendance supplémentaire, journal non intégré au format Xfce existant), `copyq` (Qt, ~35 Mo).
- **Raison** : gain mesuré de ~16 Mio sur les sessions Xfce actives, 0 démon Python, respect du mode *Ne pas déranger* et compatibilité directe avec le Centre de notifications Windows (`Win+N`).

### Optimisations mémoire profonde (passes 1 à 3)

- **Verrouillage LightDM natif (`dm-tool lock`) au lieu de `light-locker`** : `light-locker` consommait 9 à 11 Mio permanents en session QEMU pour déclencher l’écran LightDM que `dm-tool lock` appelle déjà nativement via `xflock4` (`/general/LockCommand`). Masqué via `/etc/xdg/linxos/autostart/light-locker.desktop` (`Hidden=true`).
- **Audio hors compte `lightdm`** : 5 drop-ins `/etc/systemd/user/{pipewire,pipewire-pulse,wireplumber}*.d/10-linxos-sans-lightdm.conf` (`ConditionUser=!lightdm`) évitent le lancement de `pipewire`, `wireplumber` et `pipewire-pulse` pour le greeter UID 105 (−15 à −23 Mio à l’écran de connexion), sans aucun impact sur la session utilisateur.
- **Écran de connexion (`greeter`) à tampon unique** : conservation d’une miniature floue `80×45` (~10 Ko) au lieu de garder deux fonds 1920×1080 simultanément en RAM ; `greeter` passe de 73 à **67 Mio PSS** (−6 Mio supplémentaires, −44 Mio depuis v0.4).
- **Pré-rendu PNG 48×48 de la Corbeille `We10X` / `We10X-dark`** : `xfdesktop` sous Windows chargeait `librsvg-2.so` (~2,2 Mio code + ~3–4 Mio tas) pour une seule icône SVG (`user-trash.svg`). Pré-rendre `user-trash` et `user-trash-full` en PNG 48×48 dans `paquets/themes.sh` conserve un rendu strictement identique et retire `librsvg-2.so` de `xfdesktop` (−2,7 Mio mesurés).
- **Détournement des greffons `tumblerd` désactivés et de `afc.monitor`** : les greffons Tumbler déjà coupés dans `tumbler.rc` étaient tout de même `dlopen()` par `tumblerd` (chargeant `libcrypto`, `libssl`, `libstdc++`) ; leur détournement fait chuter `tumblerd` de 5,0 à **2,8 Mio**. De même, `afc.monitor` (iPhone) est détourné tant que `usbmuxd` n’est pas installé (−3,1 Mio sous Windows) et rétabli automatiquement si `usbmuxd` est installé. `udisks2`, `mtp` (Android) et `gphoto2` (appareils photo) restent intacts.
- **Polkit (`lxpolkit`) isolé** : `GTK_THEME=Default` appliqué uniquement dans `agent-polkit` (qui ne lance jamais d’applications utilisateur), économisant ~4 à 6 Mio de tas CSS en session QEMU.
- **Réglages glibc `malloc` et noyau** : `MALLOC_MMAP_THRESHOLD_=65536` fragmentait les petites allocations GTK/EFL (+0,5–0,9 Mio/processus) ; remplacé par `MALLOC_ARENA_MAX=2`, `MALLOC_TRIM_THRESHOLD_=131072` et `MALLOC_MMAP_THRESHOLD_=262144` (seuls les gros tampons temporaires ≥ 256 Kio comme le décodage de fonds d’écran passent par `mmap`/`munmap`). `vm.vfs_cache_pressure` ramené de 50 à 100 ; `journald` borné à `RuntimeMaxUse=16M`.
- **Enlightenment Lite** : réglage des caches internes (`image_cache=2048`, `font_cache=256`, `edje_cache=16`, `edje_collection_cache=32`, `cache_flush_poll_interval=128`, module `packagekit` désactivé) tout en gardant `fileman` et 100 % de l’identité visuelle Conflux.
- **Pistes évaluées et écartées** :
  - *`GTK_THEME=Default` sur `xfsettingsd`, `xfce4-session` ou `xfdesktop`* : **rejeté** car ces processus lancent des applications utilisateur qui hériteraient du thème `Default`.
  - *Retrait du module `fileman` dans Enlightenment Lite* : **rejeté** (provoquait un écran noir du compositeur E lors du premier essai CI).
  - *KSM global (`PR_SET_MEMORY_MERGE`)* : **rejeté** pour préserver l’isolation mémoire contre les attaques par canal auxiliaire (règle sécurité).
  - *`LD_PRELOAD` pour `malloc_trim`* : **rejeté** (risque de blocage sur `fork()` et incompatibilités AppArmor/Wine).

### Compression SquashFS `zstd` et distribution BitTorrent

- **Choix** : passer SquashFS de `xz` à **`zstd` niveau 19 (`-b 1M`)**, lever le plafond technique mono-fichier à **4 Gio** (toujours un seul fichier ISO, jamais découpé) et générer automatiquement `linxos-amd64.hybrid.iso.torrent` (BEP-3 + webseed BEP-19) et `MAGNET.txt` via `paquets/generer-torrent.py` (Python stdlib uniquement, autotesté en CI).
- **Raison** : décompression bien plus rapide à l’installation (−25 % à −32 % sur le temps d’installation QEMU) et en live ; taille finale mesurée à **2 055 536 640 octets** (1,914 Gio), restant même sous le seuil GitHub Releases de 2 Gio tout en offrant le téléchargement pair-à-pair `.torrent`.

### Démarrage et détection RAM installateur

- **Démarrage UEFI** : l’élimination de `ldconfig.service` sur le chemin critique fait passer le démarrage UEFI de 5,907 s à **5,407 s** (−8,5 %). Une tentative de drop-in `systemd-binfmt.service` (`Before=`) n’a pas détaché le service de `sysinit.target` sous Debian 13 (mesuré dans `49655210827` : toujours 959 ms) ; le drop-in sans effet a été retiré (règle : aucun code mort).
- **Seuil RAM de l’installateur (`< 2,5 Go` au lieu de `< 4 Go`)** : un PC de 4 Gio expose ~3,82 Gio dans `/proc/meminfo`, ce qui activait à tort le mode performances (coupant `picom`) sur toute machine de 4 Gio. Désormais les PC ≥ 3 Go conservent `picom`, et `linxos-compositeur` ajoute une garde automatique `< 750 Mo` à l’exécution (vérifiée sur VM 384 Mio dans `49655210827`).

### Pistes fidélité reportées explicitement

- **Libellé `Xfdesktop` dans la barre globale macOS** quand aucune fenêtre n’a le focus : comportement amont de `vala-panel-appmenu` lisant `WM_CLASS`. Reporté pour ne pas maintenir un fork binaire de `xfdesktop`.
- **Survol Snap Layouts sur le bouton Agrandir** (Windows 11) et **agrandissement dynamique du dock** (macOS) : conservés dans `ECARTS.md` jusqu’à comparaison native côte à côte et mesure mémoire dédiée.

### Vague 2 — Panneau Windows 11 natif C/GTK3, barre Tahoe et intelligence locale (`sprint-v2`)

- **Panneau de réglages rapides Windows 11 natif (`linxos-rapide`, C + GTK3)** : remplace la grille Rofi sous Windows 11 par une vraie fenêtre Fluent 3×3 avec curseurs temps réel volume (`wpctl`) et luminosité, barre batterie/énergie et coins arrondis 12 px adaptatifs (`window.rapide.compose` activé uniquement lorsque le compositeur RGBA est présent, zéro artefact sans compositeur).
  - *Contrainte technique résolue* : `GDK_GL=disable` + `NO_AT_BRIDGE=1` + `malloc_trim(0)` maintiennent le coût à **12 Mo PSS** ouvert (0 Kio au repos) ; `setlocale(LC_NUMERIC, "C")` après `gtk_init()` préserve le point décimal en locale française pour `atof`/`wpctl` ; le nom du binaire `linxos-rapide` (13 car. ≤ 15) respecte la troncature `/proc/<pid>/comm` pour `pgrep -x`/`pkill -x`.
  - *Alternative écartée* : garder Rofi pour Windows 11 (pas de curseurs interactifs ni d’état actif bleu Fluent sur les tuiles) ou écrire le panneau en Python/GTK (~40 Mo PSS). Le repli Rofi reste accessible via `linxos-reglages-rapides --rofi`.

### Vague 3 — Correctifs terrain, Xlib natif sans `xdotool`, fonds sombres et compatibilité (`sprint-v3`)

- **Anti-relance de l’installateur et pré-application du profil** :
  - *Choix* : drapeau `/run/linxos-installe-ok` stoppant la boucle `session-installation`, éjection `/dev/sr*` au redémarrage + hook systemd `linxos-eject-live` (purgé de la cible installée par `installer-systeme`), entrée de menu GRUB/Syslinux live « Démarrer Lynx OS déjà installé (disque dur) », et pré-copie dans `$H/.config/xfce4/` de la barre exacte (`xfce4-panel.xml`, `launcher-*`, `*.rc`) + marqueurs de migration avant la première connexion.
  - *Raison* : empêche définitivement VirtualBox/VMware de relancer l’ISO live après installation et élimine le flash de barre GNOME à la première ouverture de session Windows 11.
- **Élimination garantie du menu GNOME sur Windows 11** :
  - *Choix* : correction de `session-init` (respect du profil, `Super_L` + `Super_R` → `linxos-demarrer`), garde-fou dans `linxos-activites` redirigeant vers `linxos-demarrer` / `linxos-vue-taches` si le profil actif est `windows`, et création d’une **Vue des tâches Windows 11** dédiée (`linxos-vue-taches`, `vue-taches.rasi`, `Win+Tab`).
- **Remplacement de `xdotool` par Xlib natif dans `linxos-ancrage.c`** :
  - *Choix* : ajout de `toutes-fenetres`, `activer` (bascule automatiquement sur le bureau cible puis focus `_NET_ACTIVE_WINDOW`) et `envoyer-bureau` directement dans `linxos-ancrage.c`.
  - *Alternative écartée* : ajouter `xdotool` à l’ISO. Le binaire C déjà présent évite toute dépendance supplémentaire et fonctionne instantanément sur tous les bureaux virtuels.
- **Fonds d’écran sombres dédiés et compatibilité zéro RAM au repos** :
  - *Choix* : ajout de `linxos-windows-sombre.svg` (Dark Bloom) et `linxos-macos-sombre.svg` (Tahoe Night) basculés automatiquement dans `themes_interface()` (sauf fond personnel `--fond`), ainsi que des paquets `exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, `sound-theme-freedesktop`, `fonts-liberation`, `fonts-crosextra-carlito`, `fonts-crosextra-caladea` (+4 Mio ISO seulement, 0 Kio RAM au repos).
  - *Alternative écartée* : `gvfs-fuse` a été volontairement écarté car il démarre un démon permanent `gvfsd-fuse` dans chaque session.
- **Limitation ISO / BitTorrent** : l’ISO reste à `1,918 Gio` (`2 059 567 104` octets, sous 2 Gio) donc distribuable à la fois en téléchargement direct mono-fichier et en `.torrent` BEP-19 WebSeed ; `iso.yml` gère déjà automatiquement le basculement en distribution `.torrent` seule si une future version dépasse 2 Gio.
- **Barre de menus macOS Tahoe transparente** : un essai intermédiaire avec fond clair opaque (`alpha=0,68`) sur les deux panneaux `panel-1`/`panel-2` créait deux rectangles gris isolés sur le ciel sombre ; la barre supérieure reste donc **100 % transparente** (`dark-mode=true`, `0,0,0,0`) comme macOS Tahoe natif, seul le dock `panel-3` bascule entre verre clair (`1,1,1,0.34`) et verre sombre (`0.12,0.12,0.16,0.56`).
- **Intelligence locale sans IA cloud ni démon résident** : toutes les fonctions intelligentes (classement adaptatif par fréquence dans `linxos-lanceur`, fichiers récents, pourcentages/couleurs/horloges/mots de passe/UUID dans `linxos-calcul-mode`, conseils matériels `linxos-assistant`, règles TOML `linxos-regles-fenetres`, règle `udev` `85-linxos-alimentation.rules` opt-in) s’exécutent à la demande à **0 Kio au repos**, sans aucun service Python ni accès réseau.
- **Pré-cache `setupcon --save-only` et miroir CI ECR** : `setupcon --save-only` a été ajouté dans le chroot, mais `console-setup.service` reste mesuré à `598–713 ms` dans QEMU `49900600504` (gain non attribuable à cette seule étape, consigné honnêtement dans `AUDIT.md`). Dans `.github/workflows/apercu.yml`, l’image `rust:1-trixie` passe sur `public.ecr.aws/docker/library/rust:1-trixie` pour éliminer les erreurs `429 Too Many Requests` de Docker Hub sur les runners GitHub Actions.

### Vague 4 — Centre de notifications + Calendrier Fluent C/GTK3, finitions CSS et coins chauds Expert (`sprint-v4`)

- **Extension de `linxos-rapide` avec `--notifications` (C + GTK3, zéro binaire supplémentaire)** :
  - *Choix* : intégrer le Centre de notifications et le Calendrier interactif (`GtkCalendar`) directement dans `paquets/sources/linxos-rapide-win.c` sous l’option `--notifications`, en deux cartes Fluent arrondies séparées par un interstice transparent, avec bascule *Ne pas déranger*, bouton *Tout effacer*, historique défilable et thème clair/sombre automatique (`#0067c0` / `#4cc2ff`).
  - *Raison* : élimine les artefacts de coins noirs de Rofi sous `xrender`, apporte un vrai calendrier Windows 11 cliquable à **0 Kio au repos / 12 Mo PSS ouvert**, et conserve le repli Rofi (`--rofi`) sur demande ou hors Windows 11.
- **Finitions GTK3 des panneaux (`css_panneau()`), onglets Thunar et nom `Centre de contrôle`** :
  - *Choix* : injecter un CSS ciblé et borné dans `~/.config/gtk-3.0/gtk.css` par profil (filet supérieur 1 px + pilules de survol arrondies pour Windows 11 ; ombre discrète de lisibilité sur la barre transparente macOS + pilules sur les docks macOS/Expert), activer les onglets natifs de Thunar par défaut (`misc-open-new-window-as-tab`), et fournir un `.desktop` `NoDisplay=true` (`StartupWMClass=linxos-verre`, `Name=Centre de contrôle`) pour `rust-glass`.
  - *Raison* : amélioration nette de la fidélité visuelle à **0 Kio RAM** et **0 octet ISO**.
- **Coins chauds Expert opt-in en C/Xlib pur (`linxos-coins`)** :
  - *Choix* : binaire C/Xlib pur `/usr/libexec/linxos/linxos-coins` (nom de 12 caractères ≤ 15 pour `/proc/<pid>/comm`), **désactivé par défaut (0 Kio)**, consommant **341 Kio PSS** une fois activé depuis le Centre Expert ou la palette (`linxos-coins-chauds`), ignorant automatiquement les fenêtres `_NET_WM_STATE_FULLSCREEN` (jeux/MPV) et rechargeable via `SIGHUP`.
  - *Alternative écartée* : `xdotool behave_screen_edge` (non installé, plus lourd) ou démon Python permanent (interdit par les principes du projet).

### Vague 5 — Menu Démarrer Windows 11 & Spotlight macOS Tahoe natifs C/GTK3 (`sprint-v5`)

- **Remplacement de Rofi par deux binaires natifs C/GTK3 à la demande (`linxos-menu` et `linxos-spot`)** :
  - *Choix* : compiler `/usr/libexec/linxos/linxos-menu` (11 car. ≤ 15, Menu Démarrer Windows 11 Fluent) et `/usr/libexec/linxos/linxos-spot` (11 car. ≤ 15, Spotlight macOS Tahoe à 2 colonnes avec panneau d’aperçu en direct), tous deux en C/GTK3 avec `GDK_GL=disable`, `NO_AT_BRIDGE=1` et `malloc_trim(0)` (**0 Kio au repos**, **14 Mo PSS** ouverts, **zéro coin noir sous `xrender`**, **+0 octet** sur l’ISO compressée `zstd-19`), en conservant `--rofi` en repli universel.
  - *Raison* : résout définitivement les coins noirs de Rofi sur les deux interfaces phares, apporte la section *Récents · 100 % local* + calcul/recherche en direct dans le Menu Démarrer Windows 11, et ferme l’écart majeur du panneau d’aperçu latéral en direct dans Spotlight (calculs, pastilles couleurs CSS, icônes 64 px, miniatures images et extraits texte).
- **Fiabilisation des workflows `depot.yml` et `iso.yml` + refonte interactive `web/index.html`** :
  - *Choix* : migrer `depot.yml` vers `public.ecr.aws/docker/library/rust:1-trixie` avec cache `rust/linxos-verre/target`, élargir `iso.yml` aux branches `sprint-*`, et moderniser `web/index.html` (100 % statique, zéro tracker/CDN, sélecteur interactif de vues par interface, lightbox plein écran et tableaux RAM/QEMU mesurés).
  - *Observation Pages* : l’environnement GitHub `github-pages` n’autorise actuellement que la branche `main` ; conformément à la règle interdisant de modifier `main` sans autorisation explicite, toutes les évolutions sont livrées sur `origin/review` en attendant le feu vert utilisateur pour la publication finale.

### Vague 6 — Snap Layouts visuels, Vue des tâches et Mission Control natifs C/GTK3 (`sprint-v6`)

- **Élimination des derniers menus Rofi à coins noirs (`linxos-snap` et `linxos-vue`)** :
  - *Choix* : compiler `/usr/libexec/linxos/linxos-snap` (11 car. ≤ 15, **8 Mo PSS**, 6 schémas visuels Fluent cliquables + Assistant d’ancrage `--choisir`) et `/usr/libexec/linxos/linxos-vue` (10 car. ≤ 15, **10 Mo PSS** en mode `--windows` Vue des tâches et **11 Mo PSS** en mode `--macos` Mission Control avec `linxos-vue.desktop` / `StartupWMClass=linxos-vue` affichant `Mission Control`), tous à **0 Kio au repos**, **zéro coin noir** et **+0 octet ISO**, avec repli `--rofi` conservé.
  - *Raison* : offre une fidélité graphique cohérente sur l’ensemble des surfaces Windows 11 et macOS Tahoe (zéro faux texte « Recherche Spotlight » dans Mission Control, vraies icônes d’applications dans Vue des tâches / Mission Control, vrais schémas géométriques Fluent dans Snap Layouts) tout en agrandissant `linxos-centre-expert` à `880×690` pour supprimer la troncature en bas de fenêtre.

### Vague 7 — Launchpad / Applications & Activités Expert (`linxos-grille`), Quick Look unifié (`linxos-look`) et passe RAM (`sprint-v7`)

- **Grille d’applications native C/GTK3 (`linxos-grille`) pour macOS Tahoe et Expert** :
  - *Choix* : compiler `/usr/libexec/linxos/linxos-grille` (13 car. ≤ 15, **14–16 Mo PSS** ouvert, **0 Kio repos**, **zéro coin noir**, `linxos-grille.desktop` affichant `Applications` dans la barre globale macOS) : mode `--macos` Tahoe clair & sombre avec catégories (`Toutes`, `Internet`, `Bureautique`, `Multimédia`, `Système`, `Outils`) et calcul live ; mode `--expert` Qogir-Dark avec bandeau des 4 bureaux virtuels (`Alt+1..4`) ; Windows 11 conserve son garde-fou strict redirigeant `linxos-activites` vers `linxos-demarrer` (`linxos-menu`), et le repli `--rofi` reste disponible.
- **Visionneuse Quick Look unifiée native C/GTK3 sur les 4 interfaces (`linxos-look`)** :
  - *Choix* : compiler `/usr/libexec/linxos/linxos-look` (11 car. ≤ 15, distinct du wrapper `/usr/bin/linxos-apercu` pour éviter tout auto-`pkill`, **13–14 Mo PSS** ouvert, **0 Kio repos**, **zéro coin noir**, `linxos-apercu.desktop` affichant `Aperçu rapide`) gérant nativement images `GdkPixbuf` (dimensions px), texte/code, dossiers, archives (`zip`/`tar`/`7z`), PDF, médias MPV et binaire hexadécimal, avec `Espace`/`Échap` fermant instantanément (boutons d’en-tête non focusables au clavier pour que `Espace` ne clique jamais un bouton par erreur).
- **Passe RAM sans aucune perte fonctionnelle** :
  - *Choix* : abaisser les seuils glibc (`MALLOC_MMAP_THRESHOLD_=65536`, `MALLOC_TRIM_THRESHOLD_=32768`) dans `60linxos-xdg`, `linxos-lite-session` et `greeter` (en conservant `MALLOC_ARENA_MAX=2`), détourner `gphoto2.monitor` lorsque `gphoto2` n’est pas installé (rétabli automatiquement si `gphoto2` est installé ; `udisks2` et `mtp` Android restent 100 % actifs), inscrire `show-thumbnails=false` par défaut dans `xfce4-desktop.xml`, et ajouter un `malloc_trim(0)` différé après le premier redessin de `linxos-moniteur` (identité graphique Lite intacte).
  - *Publication Pages* : après accord explicite de l’utilisateur, la branche `review` a été autorisée dans la politique de l’environnement `github-pages` (sans toucher `main`) pour déployer `https://joss943.github.io/linxos/` et publier `0.5.0-beta.3`.

### Vague 8 — Correctifs complets d’audit (`AUD-01`..`AUD-12`), Palette Expert native C/GTK3, `linxos-tumblerd` et rollback LUKS2 (`sprint-v8`)

- **Régénération GRUB post-rollback via `systemd-run` (`AUD-01`)** :
  - *Choix* : remplacer le sous-shell `( sleep 30; grub-mkconfig ... ) &` (tué par `KillMode=control-group` de `linxos-demarrage.service`) par une unité transitoire `systemd-run --no-block --collect --unit=linxos-grub-maj --on-active=10s /usr/libexec/linxos/demarrage menu`, ne supprimant `/var/log/linxos/menu-a-refaire` qu’après succès de `grub-mkconfig`, doublée d’un filet synchrone dans `demarrage reussi`.
  - *Raison* : zéro ralentissement du démarrage, exécution garantie hors cgroup oneshot, et prouvée automatiquement en QEMU (`LYNX_GRUB_REFAIT_OK`).
- **Support complet NVIDIA propriétaire + conservation `cryptsetup` hors LUKS (`AUD-02`, `AUD-03`)** :
  - *Choix* : ajouter `*nvidia*` (+ `/dev/nvidia0`) dans `linxos-compositeur` et `62linxos-gtk4`, activer `options nvidia-drm modeset=1` dans `linxos-nvidia`, et limiter la purge d’`installer-systeme` à `cryptsetup-initramfs` seul (conservant `cryptsetup` ~500 Ko pour ouvrir des clés USB / disques externes chiffrés LUKS).
- **Durcissement sécurité (`AUD-04`..`AUD-07`, `AUD-11`)** :
  - *Choix* : `set partage_local` `nftables` avec `timeout 30m` + filtre RFC1918 + écoute sur `$IP` seule dans `linxos-partage-local` ; `chain transfert` en `policy drop` (avec exceptions explicites `10.42.0.0/16` hotspot et `podman*`/`cni-podman*`) ; `80-linxos-profil-ssid` restreint strictement à `/etc/linxos/reseau-profils.toml` (root-only, non-symlink, vrai SSID via `nmcli`) ; chiffrement `linxos-profil-sync` migré vers **OpenPGP AES-256 authentifié (MDC + SHA-512)** avec rétrocompatibilité OpenSSL ; `#![forbid(unsafe_code)]` dans `linxos-exe`.
- **Miroir APT signé pour ArtCraft (`AUD-09`) & hygiène ISO (`AUD-08`, `AUD-10`)** :
  - *Choix* : `wordcraft`, `gridcraft` et `deckcraft` (licences libres MIT / Apache-2.0) sont désormais vérifiés par SHA-256 (`applications.sh --artcraft`) et publiés dans le dépôt APT signé `joss943.github.io/linxos/` par `depot.yml` (`01-linxos-leger` continuant d’exclure `*-cli`) ; `xfce4-notifyd` et `light-locker` sont retirés de `10-bureau.list.chroot` grâce au fichier D-Bus autonome `org.lynxos.Notifications.service` ; `networking.service` redondant avec NetworkManager est désactivé (−480 à −530 ms mesurés en QEMU BIOS).
- **Enveloppe libc `linxos-tumblerd`, `MALLOC_ARENA_MAX=1` et Palette Expert native `linxos-pal` (`AUD-12`)** :
  - *Choix* : envelopper `tumblerd` (délai fixe amont 5 min) par `/usr/libexec/linxos/linxos-tumblerd` (libc seule, mesure du travail réel CPU ns + octets écrits, arrêt propre après 16 s sans travail + `GIO_USE_VOLUME_MONITOR=unix` sur le seul enfant) et compiler **`/usr/libexec/linxos/linxos-pal`** (9ᵉ surface native C/GTK3, **12 Mo PSS**, 0 Kio repos, zéro coin noir, catégories `Tab`, badges de raccourcis, calcul live, repli `--rofi`).
  - *Raison* : supprime définitivement `tumblerd` au repos sous Windows 11 (Xvfb **100,3–100,8 Mio**, QEMU BIOS 1 Gio **408 Mio / 0 swap** record) tout en gardant 100 % des vignettes Thunar à la demande, et élimine le dernier menu Rofi à coins carrés d’Expert.
  - *Reporté* : réécriture C/GTK3 de `greeter` (60–67 Mo Python au login uniquement, libéré dès ouverture de session) gardée pour une vague ultérieure afin de ne pas cumuler de risque sur l’écran de connexion LightDM dans la même vague que les correctifs d’audit.

### Vague 9 — Presse-papiers & Émojis unifiés C/GTK3 (`linxos-clip`), menu Logo macOS clair givré, icônes symboliques natives et Windows 11 < 100 Mio (`sprint-v9`)

- **10ᵉ surface native C/GTK3 unifiée : Presse-papiers & Émojis (`linxos-clip`, `Win+V` & `Win+.`)** :
  - *Choix* : remplacer les deux menus Rofi (`linxos-presse-papiers` + `linxos-emojis`) et le fork `python3 -c` de décodage par un unique binaire C/GTK3 `/usr/libexec/linxos/linxos-clip` (`paquets/sources/linxos-clip-ui.c`, 11 car. ≤ 15, **9 Mo PSS** Presse-papiers / **13 Mo PSS** Émojis, largeur fixe **432 px**, **0 Kio repos**, **zéro coin noir**, `linxos-clip.desktop` affichant `Presse-papiers` dans la barre globale macOS) : 2 onglets interactifs (*Presse-papiers* & *Émojis & Symboles*), recherche multi-mots insensible aux accents, **épingles en RAM uniquement (`★`)** dans `XDG_RUNTIME_DIR` (mode `0600`, jamais sur disque), suppression unitaire (`×`), activation 1 clic de `linxos-clipd`, 119 émojis et symboles classés par 6 catégories, repli `--rofi` préservé.
  - *Contrainte technique résolue* : copie X11 via `fork`/`pipe`/`xclip` avec redirection `stdout`/`stderr` vers `/dev/null` (évite tout blocage `popen`/`pclose` quand le démon `xclip` hérite des descripteurs) et traitement de `--help` avant tout accès à `$HOME` (support des environnements système sans `HOME`).
- **Menu Logo macOS clair givré & −2,7 Mio PSS sur macOS Tahoe** :
  - *Choix* : passer `/panels/dark-mode` à `false` en variante `macos:clair` (en conservant `true` en `macos:sombre`) et appliquer le CSS blanc + ombre de lisibilité uniquement sur les barres supérieures (`.xfce4-panel.panel`, `.-vala-panel-appmenu-core`), tandis que les menus déroulants (`menu`) héritent nativement de `MacTahoe-Light` (verre clair givré `#f8f8fc`, texte `#1d1d1f`, survol `#007aff`).
  - *Bénéfice mesuré* : corrige le contraste anachronique du menu Logo sombre en mode clair (`6c-macos-menu-logo.png`) **et** économise **−2,7 Mio PSS** (`120,1 → 117,5 Mio` dans `50652552145`) en évitant à `xfce4-panel` et `wrapper-2.0` de charger simultanément les deux feuilles de styles GTK clair et sombre.
- **Icônes symboliques natives & dconf sans démon au démarrage** :
  - *Choix* : créer 3 icônes symboliques 16×16 (`linxos-controle-symbolic.svg` interrupteurs doubles macOS, `linxos-rapide-symbolic.svg` curseurs Fluent Windows 11, `linxos-notifs-symbolic.svg` cloche Fluent), pré-rendre `linxos-logo.png` en 24×24 et 48×48 dans `hicolor`, pré-compiler `color-scheme='classic'` dans `/etc/dconf/db/local.d/00-linxos` avec garde `mousepad_theme()` (n’appelle `gsettings set` que si la valeur diffère), et affiner `linxos-centre-expert` (`900×720`, marges compactes sans coupure en bas de fenêtre + actions SSID/Palette/Presse-papiers).
  - *Résultat* : **Windows 11 passe officiellement sous les 100 Mio au repos (`99,8 Mio`, −21,5 % vs bêta 1)** dans `50652552145`, et **macOS Tahoe descend à `117,5 Mio` (−11,1 %)**, à **+0 octet ISO** (`2 059 567 104` octets).

### Vague 10 — `Win+X` & `Ctrl+Alt+Suppr` natifs (`linxos-winx`), *À propos de Lynx OS* natif (`linxos-apropos`) et Notifications unifiées (`sprint-v10`)

- **11ᵉ surface native C/GTK3 : `linxos-winx` (Menu rapide `Win+X` + Écran de sécurité `Ctrl+Alt+Suppr`)** :
  - *Choix* : éliminer les deux derniers dialogues Rofi de Windows 11 (`linxos-menu-rapide`, qui présentait des coins carrés noirs et coupait le bas de la liste, et `linxos-demarrer --securite`, simple liste sans icônes) par un unique binaire C/GTK3 `/usr/libexec/linxos/linxos-winx` (`paquets/sources/linxos-winx-ui.c`, 11 car. ≤ 15, **13 Mo PSS** ouvert, **0 Kio repos**, **zéro coin noir**, repli `--rofi` préservé).
  - *Détails* : `--menu` (`356 px`) affiche les 19 actions sans défilement (icônes symboliques 16 px, séparateurs logiques, raccourcis à droite, pied Session 4 boutons *Verrouiller / Déconnexion / Redémarrer / Arrêter*, synchronisé clair & `Dark Bloom`) ; `--securite` peint un dégradé radial bleu Fluent plein écran en Cairo avec avatar + nom utilisateur et pilules d’action avec icônes.
- **12ᵉ surface native C/GTK3 : `linxos-apropos` (*À propos de Lynx OS*)** :
  - *Choix* : remplacer la boîte `zenity --info` de `linxos-a-propos` par `/usr/libexec/linxos/linxos-apropos` (`paquets/sources/linxos-apropos-ui.c`, 14 car. ≤ 15, **12 Mo PSS** ouvert, `412 px`, **0 Kio repos**, **zéro coin noir**, repli `--zenity` préservé, `linxos-apropos.desktop` affichant `À propos` dans la barre globale macOS).
  - *Raison* : lecture matérielle 100 % pure C (`/proc`, `/sys`, `statvfs`, `uname`) sans fork externe, esthétique *À propos de ce Mac* (point rouge actif + 2 points désactivés sur macOS Tahoe, adapté Fluent/Expert/Lite), version explicite `0.5 bêta` (évite d’afficher le `VERSION_ID=13` de la base Debian) et bouton *Copier la fiche* (résumé anonymisé sans nom d’hôte, utilisateur ni IP).
- **Centre de notifications + Calendrier natif unifié sur macOS Tahoe et Expert** :
  - *Choix* : étendre `linxos-rapide --notifications` avec `LINXOS_NOTIF_HAUT=1` (ancrage haut-droite sous la barre supérieure) et `LINXOS_NOTIF_STYLE=macos|expert` (accents `#007aff`/`#0a84ff` ou `#3584e4`, `linxos-rapide.desktop` affichant `Notifications` dans la barre globale macOS), retirant Rofi des notifications sur les 3 profils principaux sans ajouter aucun binaire supplémentaire (**12 Mo PSS**, 0 Kio repos, +0 octet ISO).



