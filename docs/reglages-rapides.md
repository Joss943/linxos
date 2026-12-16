# Réglages rapides et Centre de contrôle

Ouvrir les réglages depuis la barre ou avec `Win+A` dans le profil Windows. Choisir une action pour l’appliquer et fermer le panneau ; Échap annule. Les douze commandes couvrent le Wi-Fi, le Bluetooth, le mode avion, l’éclairage nocturne, *Ne pas déranger*, le mode performances, le moniteur système, le son, le thème (clair/sombre/automatique), le partage de connexion, le réseau et les paramètres.

## macOS Tahoe : panneau `rust-glass` 0.4.0

Le profil macOS utilise [rust-glass 0.4.0](https://github.com/MasterKPG/rust-glass/tree/v0.4.0) pour le centre de contrôle :

- **Clair et sombre synchronisés** : l’apparence suit automatiquement `~/.config/linxos/variante-appliquee` (`ctx.theme.dark`) ainsi que l’état actif de chaque réglage (tuiles actives en style `.prominent()`).
- **Curseurs intégrés** : un curseur de volume en direct (`wpctl`, temps réel) et un curseur de luminosité affiché automatiquement lorsqu’un rétroéclairage matériel est présent dans `/sys/class/backlight/*`.
- **Repli automatique** : le lanceur vérifie la mémoire (2 000 000 Kio), les droits sur `/dev/dri/renderD*` et la présence d’un GPU Vulkan intégré ou dédié. En mode performances, sans GPU adapté ou en cas d’erreur, il bascule sans bruit sur la grille Rofi de 440 px.
- **Zéro processus résident** : le panneau ne tourne que lorsqu’il est ouvert. Les effets de réfraction portent sur son propre fond (sans capturer le bureau entier).

## Windows 11 : panneau natif Fluent (`linxos-rapide`, C / GTK3)

- **Binaire natif léger** (`/usr/libexec/linxos/linxos-rapide`, `Win+A`) : **0 Kio au repos**, **12 Mo PSS** à l’ouverture (`GDK_GL=disable`, `NO_AT_BRIDGE=1`, `malloc_trim(0)`).
- **Fidélité Windows 11** : grille de **3×3 tuiles Fluent** avec état actif accentué bleu (`#0067c0` en clair, `#4cc2ff` en sombre), **curseur de volume en direct** (`wpctl`) + bouton muet, **curseur de luminosité** automatique si rétroéclairage détecté (`/sys/class/backlight/*`), pied de panneau affichant la batterie et le profil d’alimentation cliquable (`linxos-energie menu`), accès direct Réseau et Paramètres, et coins arrondis 12 px adaptatifs au compositeur.
- **Repli Rofi** : disponible sur demande via `linxos-reglages-rapides --rofi` (ou sur le profil Expert) avec raccourcis clavier `Alt+↑`/`↓` pour le volume.
- Le Centre de notifications Windows 11 (`Win+N`, `linxos-notifications`) s’ouvre à la demande, relit le journal de `linxos-notifyd` (`~/.cache/xfce4/notifyd/log`), gère *Ne pas déranger* et l’effacement, sans aucun processus permanent.

## Moniteur du bureau

Le moniteur système (réécrit en C pur Xlib + Cairo, sans GTK ni Pango) apparaît par défaut dans Expert et Lite, et reste masqué dans Windows et macOS. Pour changer ce choix, cliquer sur **Moniteur** ou lancer `linxos-interface --moniteur on|off|auto`. Le choix persiste dans `~/.config/linxos/moniteur-preference`.

## Validation CI

L’aperçu CI teste les grilles Rofi claires et sombres (440 px), le panneau `rust-glass` en mode clair (`6i-macos-verre.png`) et sombre (`6j-macos-verre-sombre.png`) sur Mesa logiciel (`LINXOS_VERRE=test`), le clic sur la douzième tuile et le Centre de notifications Windows (`5s-windows-notifications.png`). Les mesures Vulkan logiciel ne caractérisent pas un GPU physique.
