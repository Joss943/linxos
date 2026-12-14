# Réglages rapides

Ouvrir les réglages depuis la barre ou avec Win+A dans le profil Windows. Choisir une action pour l’appliquer et fermer le panneau. Échap annule. Les douze commandes couvrent les radios, le mode avion, l’éclairage nocturne, les notifications, les performances, le moniteur, le son, le thème, le partage et les paramètres.

Le profil macOS utilise [rust-glass 0.4.0](https://github.com/MasterKPG/rust-glass/tree/v0.4.0) pour le centre de contrôle. Les effets de réfraction portent sur le dégradé et les éléments du panneau. Aucune capture du bureau ne sert de fond. La barre, les fenêtres et le dock restent gérés par Xfce. Le rendu ne tourne que pendant l’ouverture du panneau.

Le lanceur vérifie la mémoire (2 000 000 Kio), les droits sur le périphérique de rendu et la présence d’un GPU Vulkan intégré ou dédié. En mode performances, sans accélération ou en cas d’erreur de démarrage, il ouvre la grille Rofi de 440 px. Les deux vues reçoivent les mêmes états et renvoient le numéro du réglage à appliquer. Les libellés existent en français et en anglais. Le bouton Son coupe ou rétablit le son. La luminosité ne dispose pas de curseur.

Le moniteur apparaît par défaut dans Expert et reste masqué dans Windows et macOS. Pour changer ce choix, cliquer sur **Moniteur** ou lancer `linxos-interface --moniteur on` ou `off`. Le choix persiste dans `~/.config/linxos/moniteur-preference`. La commande `linxos-interface --moniteur auto` rétablit le réglage du profil.

Pour le développement, construire avec une chaîne Rust récente (image `rust:1-trixie`). Le verrou Cargo fixe les dépendances. L’aperçu teste aussi `LINXOS_VERRE=test` sur Mesa logiciel pour capturer la fenêtre sans carte dédiée. Ses mesures ne caractérisent pas un GPU physique.
