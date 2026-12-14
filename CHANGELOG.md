# Notes de version

## Candidat de développement issu de la v0.4

### Installation et récupération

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

Les méthodes et les limites des tests figurent dans [AUDIT.md](AUDIT.md) et [ECARTS.md](ECARTS.md). Cette branche ne publie aucune version stable.
