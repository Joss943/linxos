# Outils avancés, Cockpit Expert et utilitaires système

Tous ces outils fonctionnent **100 % hors ligne**, sans télémétrie, sans démon Python permanent et à **0 Mo de RAM au repos** (sauf `linxos-clipd` s’il est activé manuellement : ~336 Kio PSS).

## Lanceur universel hors ligne (`linxos-lanceur`, Rust)

- **Calculs, couleurs, fuseaux et générateurs** (`Super+Espace` sous macOS, `Super+Maj+P` sous Expert, barre de recherche du menu Démarrer Windows 11, `linxos-calcul`) : opérations scientifiques (`sqrt`, `sin`, `cos`, `ln`, `exp`, `^`), pourcentages naturels (`15% de 240`, `120 + 20%`), bases (`hex`, `bin`, `oct`, `dec`), couleurs CSS (`#38a3f0 in rgb`/`hsl`/`hex`), horloges mondiales hors ligne (`heure tokyo`), générateur cryptographique `mdp [N]` & `uuid` (`/dev/urandom`), dates (`+30 jours`, `semaine`) et unités (températures, longueurs, masses, données SI/binaires).
- **Classement adaptatif et fichiers récents** : `linxos-lanceur liste intelligents` trie les applications par fréquence d’utilisation locale ; `linxos-lanceur recents [N]` (et `Alt+3` dans Spotlight ou le menu Démarrer Windows 11) liste les derniers fichiers modifiés dans `$HOME` sans démon d’indexation.
- **Recherche de fichiers** (`f <terme>` dans Spotlight, ou `linxos-lanceur fichiers <terme>`) : utilise `fd` (`fdfind`) si disponible, sinon parcours récursif Rust natif.
- **Snippets TOML** (`Super+Maj+K`, `linxos-snippets`, préfixe `s` dans Spotlight) : modèles configurables dans `~/.config/linxos/snippets.toml` avec variables dynamiques `{{date}}` et `{{heure}}`.
- **Sélecteur d’emojis** (`Win+.` / `Super+.`, `linxos-emojis`, préfixe `e` dans Spotlight) : 96 emojis courants avec recherche FR et EN hors ligne.
- **Routines enchaînables** (`Super+Maj+A`, `linxos-actions`, préfixe `a` dans Spotlight) : petites actions déclarées dans `~/.config/linxos/actions.toml` (ouvrir un ensemble d’applications, basculer le mode performances, activer un profil réseau…).
- **Règles de placement de fenêtres** (`linxos-regles-fenetres`) : fichier TOML déclaratif (`~/.config/linxos/regles-fenetres.toml`, `--init`, `--lister`, `--appliquer`) plaçant automatiquement chaque application sur son bureau virtuel et sa zone d’écran.
- **Assistant système proactif** (`linxos-assistant`) : diagnostic intelligent RAM, disque, batterie, zram, pare-feu et mises à jour (`--recommandations`, `--bilan` ou interface 1 clic) à 0 Mo au repos.
- **Énergie adaptative sans démon** (`85-linxos-alimentation.rules` + `/usr/libexec/linxos/evenement-alim`) : bascule automatique entre les profils d’énergie au branchement/débranchement secteur sur événement `udev` (opt-in via `/etc/linxos/energie-auto`).

## Fenêtres, espaces et confort quotidien

- **Mosaïque et dispositions** (`linxos-ancrage`, C/Xlib pur) : `Super+T` (maître/pile), `linxos-ancrage grille`, `colonnes`, `Win+flèches`, `Win+Z`, marges configurables (`~/.config/linxos/mosaique-marge`).
- **Espaces de travail** (`linxos-espaces`) : enregistrer et restaurer un arrangement d’applications/fenêtres par nom (`enregistrer`, `restaurer`, `lister`, `supprimer`).
- **Presse-papiers mémoire** (`linxos-clipd`, C/Xlib ~336 Kio, opt-in) : historique en RAM uniquement (`$XDG_RUNTIME_DIR`, jamais persisté sur disque), effacement atomique de la sélection X11 (`linxos-presse-papiers --effacer`).
- **Capture d’écran unifiée** (`Super+Maj+S`, `linxos-capture`) : zone, fenêtre ou écran complet, même raccourci sur les profils Xfce.
- **Aperçu rapide de fichier** (`linxos-apercu`) : prévisualisation rapide image, PDF (`pdftoppm`), texte ou média à la demande.

## Cockpit Expert et utilitaires système

Accessibles depuis le **Centre Expert** (`linxos-centre-expert`, 6 onglets dont *Outils, Conteneurs & VM*) ou en ligne de commande :

- **Mises à jour sûres** (`linxos-maj`) : vue claire des paquets APT et Flatpak disponibles, création automatique d’un instantané Btrfs `avant-maj` avant installation.
- **Restauration fichier par fichier** (`linxos-restaurer-fichier`) : parcours des instantanés `/.instantanes`, recherche, aperçu et restauration ciblée d’un fichier système.
- **Profils réseau** (`linxos-profil-reseau`, `linxos-entretien profil-reseau:maison|bureau|public`) : bascule en 1 clic entre *Maison*, *Bureau* et *Public* (mode renforcé : SSH coupé, MAC aléatoire, DNS Quad9), avec association optionnelle par SSID (`~/.config/linxos/reseau-profils.toml`).
- **Modes d’alimentation** (`linxos-energie`) : `performance`, `equilibre`, `economie` et adaptation automatique sur batterie (`auto`), pilotant `powerprofilesctl` et les effets `picom`.
- **Migration de profil hors ligne** (`linxos-profil-sync`) : export/import des réglages Lynx en `.tar.zst` avec chiffrement optionnel OpenSSL AES-256-CBC PBKDF2 (`--chiffrer`), sans cloud et avec liste blanche stricte à l’import.
- **Diagnostic étendu** (`linxos-docteur`, Rust) : `--etat`, `--securite`, `--disque`, `--batterie`, `--materiel`, `--ports`, `--historique`, `--export`.
