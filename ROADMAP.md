# Roadmap — idées et priorité

Échelle : douleur et valeur 1 (faible) à 5 (forte). Complexité : S/M/L. Impact RAM/disk : estimation de conception seulement, la taille et la RAM doivent être mesurées avant livraison.

| Priorité | Idée | Origine / douleur observée | Douleur × valeur | Complexité | Impact RAM/disque | Verdict |
|---|---|---|---:|---|---|---|
| P0 | Calculs dans Spotlight et palette Expert | Les lanceurs Raycast incluent calculs et actions; voir [Raycast Quickstart](https://manual.raycast.com/quickstart). Besoin d’un calcul ponctuel sans ouvrir une application. | 4 × 5 | M | quelques Ko au repos (mode à la demande), binaire Rust minime + xclip | Calcul et copie validés sous Xvfb, calcul vérifié dans la racine installée. |
| P0 | Tuiles de réglages 2 × 6 | Les panneaux natifs Windows/macOS regroupent des commandes fréquentes. [Microsoft Quick Settings](https://support.microsoft.com/en-us/accessibility/windows/navigate-and-explore-the-windows-taskbar) | 4 × 4 | S | aucune mémoire permanente; aucun paquet | Grille de 440 px vérifiée dans les deux profils. |
| P0 | Moniteur auto selon le profil | Un widget de métriques fixe est visible sur les captures Win/macOS et coûte 4 Mo PSS dans la mesure Xvfb actuelle. | 3 × 4 | S | environ −4 Mo PSS Win/macOS à confirmer; 0 octet paquet | Comportement vérifié. Voir AUDIT.md pour les totaux de session. |
| P1 | Recherche de fichiers, snippets, emojis et routines dans les lanceurs | Spotlight/Raycast/Alfred réunissent fichiers, calculs, conversions, snippets et actions locales. | 4 × 5 | M | 0 Mo au repos (binaire Rust `linxos-lanceur` + TOML local) | **Livré** : recherche locale instantanée (`fd`/`find`), convertisseur unités/bases, snippets TOML (`Super+Maj+K`), 96 emojis (`Win+.`), routines TOML (`Super+Maj+A`). |
| P1 | Snap flyout sur bouton Agrandir | Windows 11 présente ses dispositions au survol du bouton maximiser et Win+Z. [Microsoft Snap](https://support.microsoft.com/en-us/windows/experience/snap-your-windows) | 4 × 5 | L | pas de service attendu | Reporter : le gestionnaire XFWM ne fournit pas les événements Win32 équivalents ; `Win+Z` et la grille Expert couvrent déjà le clavier. |
| P1 | Dock macOS magnifiable | Le Dock de macOS permet agrandissement; [réglages du Dock Apple](https://support.apple.com/en-za/guide/mac-help/-mchlp1119/mac). | 3 × 4 | M | la configuration actuelle choisit Docklike pour éviter Plank (~28 Mo) | Reporter jusqu’à mesure du coût et test sur machine basse performance. |
| P1 | Centre de contrôle volume/luminosité en curseurs | Les réglages rapides actuels activent/désactivent le son mais n’ont pas de curseur de volume ou de luminosité | 4 × 4 | M | 0 Mo au repos (`rust-glass` à la demande) | **Livré dans `rust-glass`** (volume `wpctl` temps réel + luminosité `/sys/class/backlight/*`) et `Alt+↑`/`↓` dans Rofi. |
| P1 | Snap groups / dispositions par espace | Windows et PowerToys conservent et relancent des groupes; [PowerToys Workspaces](https://learn.microsoft.com/en-gb/windows/powertoys/workspaces). | 4 × 4 | M | config utilisateur, aucun daemon | **Livré** : `linxos-ancrage` (mosaïque, grille, colonnes, marges) + `linxos-espaces` (sauvegarde/restauration) testés en CI. |
| P2 | Mission Control façon Tahoe | Fonction native pour visualiser bureaux et fenêtres. | 3 × 4 | L | mémoire à mesurer | Reporter : capture et comportement natifs requis. |
| P2 | « Launchpad » paginé exact Tahoe | En contradiction avec la suppression de Launchpad en macOS 26 et l’arrivée de Apps. [Apple macOS Tahoe](https://support.apple.com/en-gb/guide/mac-help/apd07d671600/26/mac/26), [contexte sur Launchpad](https://www.macrumors.com/2025/06/09/MACOS-TAHOE-LAUNCHPAD-APP-LIBRARY/). | 2 × 3 | M | mémoire à mesurer | Ne pas appeler cela une fonction fidèle à Tahoe; éventuelle grille Lynx reste personnalisable. |

## Hors roadmap immédiate

- Les fonctionnalités « snippets », actions contextuelles et historique de commandes de Raycast demandent un modèle de confidentialité, effacement et permissions avant implémentation.
- Nouveaux sons/cursors, animations, raccourcis et fonds ne seront pas ajoutés sans capture de référence sous Windows 11/macOS Tahoe et validation du coût.

## Socle commun aux quatre interfaces

La douleur et la valeur sont des choix de priorisation sur cinq. Les signalements illustrent un problème et ne mesurent pas sa prévalence. Les lignes regroupées dans le Docteur partagent un seul binaire. Les tailles des paquets et les PSS observées sont consignées dans [l’audit](AUDIT.md).

| Priorité | Besoin et origine | Douleur × valeur | Complexité | RAM et disque | Décision |
|---|---|---:|---|---|---|
| P0 | Éviter les secrets dans les journaux, défaut reproduit avec le [test d’installation](tests/journal-prive.sh) | 5 × 5 | S | Aucun processus supplémentaire, journaux plus courts | Désactiver le traçage, restreindre le fichier et vérifier les deux modes d’installation |
| P0 | Prouver la restauration après une panne comme dans [Snapper](https://doc.opensuse.org/documentation/leap/reference/html/book-reference/cha-snapper.html) | 5 × 5 | M | QEMU et copie de disque en CI uniquement | Démarrer l’entrée GRUB et vérifier le retour du système et du fichier témoin |
| P0 | Son perdu après une [migration Debian](https://www.reddit.com/r/debian/comments/1x38pa9/alder_laken_audio_broken_after_upgrade_from/) ou [problème PipeWire](https://www.reddit.com/r/debian/comments/1trw6s0/cannot_install_pipewire_on_debian_trixie_upgraded/) | 4 × 5 | S | Docteur à la demande | Distinguer les services audio de session et leur absence |
| P0 | [Wi-Fi indisponible au démarrage](https://github.com/ublue-os/bazzite/issues/3774) | 4 × 5 | S | Lecture sysfs | Distinguer blocages physiques et logiciels avant toute réinitialisation |
| P0 | Partager un diagnostic sans identifier le propriétaire, principe de minimisation illustré par [Kicksecure](https://www.kicksecure.com/wiki/Security-misc) | 5 × 4 | M | Rapport texte local sur demande | Liste fermée de champs et création exclusive |
| P0 | Après une mise à jour, retrouver le changement, question commune aux [options de récupération Windows](https://support.microsoft.com/en-us/windows/experience/backup-recovery/backup-restore-and-recovery-in-windows) | 4 × 5 | S | Journaux dpkg existants | Afficher les versions successives et ignorer les commandes saisies |
| P0 | Réduire les lectures pendant l’installation avec [SquashFS](https://manpages.debian.org/trixie/squashfs-tools/unsquashfs.1.en.html) | 4 × 5 | M | Deux files de 16 et 8 Mio, uniquement pendant la copie | Comparer au chemin classique sur le même support |
| P1 | Rendre compréhensibles les ports ouverts et les protections du poste, [durcissement Kicksecure](https://www.kicksecure.com/wiki/Security-misc) | 4 × 4 | S | ss et nft à la demande | Séparer la liste locale détaillée du rapport partageable |
| P1 | Alerter sur l’espace saturé, [gestion du stockage macOS](https://support.apple.com/guide/mac-help/change-storage-settings-mchl3d437fbc/mac) | 4 × 4 | M | `linxos-docteur --disque` à la demande (0 Mo au repos) | **Livré** : occupation racine, instantanés Btrfs, caches APT/journal et estimation de marge, sans suppression automatique de données personnelles. |
| P1 | Récupérer un fichier système depuis un instantané Btrfs (façon Time Machine) | 5 × 5 | M | `linxos-restaurer-fichier` (0 Mo au repos, lecture `/.instantanes`) | **Livré** : liste, recherche, aperçu et restauration fichier par fichier depuis les instantanés Btrfs système (validé en CI). |
| P1 | Gestionnaire de mises à jour sûr, profils réseau, énergie et migration de profil hors ligne | 4 × 5 | M | 0 Mo au repos (`linxos-maj`, `linxos-profil-reseau`, `linxos-energie`, `linxos-profil-sync`) | **Livré** : mises à jour APT/Flatpak avec instantané auto, profils Maison/Bureau/Public, modes performance/équilibré/économie et export/import profil `.tar.zst` chiffrable AES-256. |
| P1 | Exporter un média de secours comme [MX Snapshot](https://mxlinux.org/wiki/help-files/help-mx-save-system-to-iso-snapshot/) | 4 × 4 | L | Seconde image et espace de travail | Prévoir un mode sans secrets et une validation du périphérique |
| P2 | Système A/B comme [ChromiumOS](https://www.chromium.org/chromium-os/developer-library/reference/device/disk-format/) | 4 × 3 | L | Deux racines plus métadonnées de vérification | Conserver la disposition Btrfs et GRUB compatible avec les disques existants |
| P2 | Générations [NixOS](https://wiki.nixos.org/wiki/Nixos-rebuild) ou déploiements [Silverblue](https://docs.fedoraproject.org/en-US/fedora-silverblue/_attachments/silverblue-cheatsheet.pdf) | 3 × 3 | L | Gestionnaire et stockage à requalifier | Reporter tout changement incompatible avec les mises à jour dpkg |
| P2 | Séparer applications et système comme les [modèles Qubes](https://www.qubes-os.org/doc/software-update-vm/) | 3 × 2 | L | Machines virtuelles supplémentaires | Hors cible des petits PC |

### Limites de comparaison

La [documentation Microsoft](https://support.microsoft.com/en-us/windows/deployment/install-upgrade/go-back-to-the-previous-version-of-windows) décrit en général une fenêtre de dix jours après une montée de version. Ce délai ne chiffre ni le temps de restauration ni le coût de stockage. La disposition ChromiumOS documente deux racines sur disque et des partitions secondaires réduites sur clé USB. Les tailles de cette clé de référence ne prédisent pas celles de Debian. Les mesures Lynx doivent rester séparées.

La recherche a identifié plusieurs témoignages Debian sur le son et un ticket précis sur la radio. Le forum Debian a refusé la consultation automatisée. Aucune fréquence n’est extrapolée à l’ensemble des utilisateurs et aucun résultat chiffré n’est attribué à Phoronix sans mesure comparable.
