# Notes de version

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
