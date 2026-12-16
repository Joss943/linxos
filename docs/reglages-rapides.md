# Réglages rapides et Centre de contrôle

Ouvrir les réglages depuis la barre ou avec `Win+A` dans le profil Windows. Choisir une action pour l’appliquer et fermer le panneau ; Échap annule. Les douze commandes couvrent le Wi-Fi, le Bluetooth, le mode avion, l’éclairage nocturne, *Ne pas déranger*, le mode performances, le moniteur système, le son, le thème (clair/sombre/automatique), le partage de connexion, le réseau et les paramètres.

## macOS Tahoe : panneau `rust-glass` 0.4.0

Le profil macOS utilise [rust-glass 0.4.0](https://github.com/MasterKPG/rust-glass/tree/v0.4.0) pour le centre de contrôle :

- **Clair et sombre synchronisés** : l’apparence suit automatiquement `~/.config/linxos/variante-appliquee` (`ctx.theme.dark`) ainsi que l’état actif de chaque réglage (tuiles actives en style `.prominent()`).
- **Curseurs intégrés** : un curseur de volume en direct (`wpctl`, temps réel) et un curseur de luminosité affiché automatiquement lorsqu’un rétroéclairage matériel est présent dans `/sys/class/backlight/*`.
- **Repli automatique** : le lanceur vérifie la mémoire (2 000 000 Kio), les droits sur `/dev/dri/renderD*` et la présence d’un GPU Vulkan intégré ou dédié. En mode performances, sans GPU adapté ou en cas d’erreur, il bascule sans bruit sur la grille Rofi de 440 px.
- **Zéro processus résident** : le panneau ne tourne que lorsqu’il est ouvert. Les effets de réfraction portent sur son propre fond (sans capturer le bureau entier).

## Windows 11 et mode Rofi

- Grille de 2 colonnes × 6 tuiles (440 px) s’adaptant au thème clair ou sombre (`Fluent-round-Light` / `Fluent-round-Dark`) et à la barre des tâches sombre.
- Raccourcis clavier `Alt+↑` / `Alt+↓` pour ajuster le volume par pas de 10 % directement depuis le panneau, et affichage du profil d’alimentation actif (`powerprofilesctl`).
- Le Centre de notifications Windows 11 (`Win+N`, `linxos-notifications`) s’ouvre à la demande, relit le journal de `linxos-notifyd` (`~/.cache/xfce4/notifyd/log`), gère *Ne pas déranger* et l’effacement, sans aucun processus permanent.

## Moniteur du bureau

Le moniteur système (réécrit en C pur Xlib + Cairo, sans GTK ni Pango) apparaît par défaut dans Expert et Lite, et reste masqué dans Windows et macOS. Pour changer ce choix, cliquer sur **Moniteur** ou lancer `linxos-interface --moniteur on|off|auto`. Le choix persiste dans `~/.config/linxos/moniteur-preference`.

## Validation CI

L’aperçu CI teste les grilles Rofi claires et sombres (440 px), le panneau `rust-glass` en mode clair (`6i-macos-verre.png`) et sombre (`6j-macos-verre-sombre.png`) sur Mesa logiciel (`LINXOS_VERRE=test`), le clic sur la douzième tuile et le Centre de notifications Windows (`5s-windows-notifications.png`). Les mesures Vulkan logiciel ne caractérisent pas un GPU physique.
