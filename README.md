# LinX OS

Distribution Linux **ultra-légère**, basée sur **Debian 13 « Trixie »**, pour les vieux PC comme pour les récents.
Jeux, cybersécurité, bureautique, développement, programmes Windows.

## LinX Desktop

Un bureau moderne façon GNOME et macOS, construit sur les briques légères de Xfce :

- **Barre du haut** façon GNOME : « Activités » à gauche, date et heure au centre, icônes système à droite
- **Dock façon macOS** (Plank) : icônes carrées WhiteSur, agrandissement au survol, masquage intelligent, rebond au lancement
- **Effets modernes** (picom) : coins arrondis, flou, ombres douces, animations d'ouverture et de fermeture.
  Sur un vieux PC, bascule seule en mode logiciel. Pour les couper : `touch ~/.config/linxos/sans-effets`
- **Thème WhiteSur** sombre (le thème GTK le plus étoilé sur GitHub) et police Cantarell (celle de GNOME)
- Écran de connexion moderne (slick-greeter), écran de démarrage animé (Plymouth)
- **Touche Super** = menu des applications

## Légèreté

| Bureau seul (disque) | Taille |
|---|---|
| **LinX Desktop** | **2,0 Go** |
| Debian Xfce | 3,1 Go |
| Debian GNOME | 3,9 Go |

Comment : aucun paquet « recommandé », pas de documentation ni de traductions autres que
français et anglais, swap compressé en RAM (zram zstd), MGLRU, systemd-oomd, impression
à la demande, aucune appli lourde imposée.

## Compatibilité

- **Vieux et nouveaux PC** : BIOS et UEFI, tous les firmwares Debian, Intel, AMD et NVIDIA (pilote libre), processeurs 64 bits
- **Secure Boot** : démarre avec shim et le noyau signés Debian
- **NVIDIA** : au premier démarrage, LinX détecte la carte et propose le pilote officiel,
  avec l'enrôlement de la clé Secure Boot (MOK). Également dans le menu : « Pilote NVIDIA »
- **Programmes Windows** : Wine 32 et 64 bits intégré, double-clic sur un `.exe` ou un `.msi`.
  Bottles est proposé en option pour les jeux.

## Applications

Incluses : Chromium (économiseur de mémoire), Thunar, terminal, éditeur, visionneuses, mpv,
git, build-essential, Python, Node.js, podman, distrobox, nmap, tcpdump, aircrack-ng, john,
sqlmap, et les outils Rust ripgrep, fd, bat et eza.

**Au choix au premier démarrage** (« Applications LinX ») : Steam, Lutris, Heroic, LibreOffice,
OnlyOffice, Thunderbird, VLC, GIMP, Kdenlive, OBS, Discord, VS Code, Wireshark, Bottles.

Cyber complet : `linxos-kali` ouvre un Kali Linux en conteneur (Wireshark, hashcat, Metasploit…).

## Outils LinX en Rust

- `linxos-exe` : lance les programmes Windows. Lit l'en-tête PE (32 ou 64 bits), prépare Wine,
  puis se remplace par Wine : aucun processus ne reste en mémoire. Binaire de 400 Ko, sans dépendance.

Source : `config/includes.chroot_before_packages/usr/src/`. Compilé pendant la construction de l'ISO.

## Construire l'ISO

**Dans le cloud (recommandé)** : onglet *Actions* du dépôt → « Construire l'ISO » → *Run workflow*.
L'ISO apparaît en artefact au bout de 30 à 40 minutes. Pousser un tag `vX.Y` la publie en Release.

**Sur ton PC** (il faut podman et sudo) :

```bash
./build-iso.sh
```

## Organisation

- `auto/config` : options de la distribution (Debian 13, Secure Boot, firmwares, démarrage)
- `config/package-lists/` : paquets, classés par thème
- `config/includes.chroot/` : fichiers du système (bureau, dock, effets, RAM, scripts)
- `config/hooks/normal/0500-linxos.hook.chroot` : Wine, compilation Rust, thèmes, identité, allègement

## Licence

LinX OS est distribué sous licence **GNU GPL v3.0 ou ultérieure** : voir [LICENSE](LICENSE).
Les logiciels inclus (Debian, Xfce, WhiteSur, Plank, picom, Wine…) gardent leur propre licence.
