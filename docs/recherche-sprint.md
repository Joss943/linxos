# Recherche et analyse — Sprint R&D (0.5.0 → 0.5.1)

Étude comparative des environnements de bureau, distributions et outils de productivité majeurs, croisée avec les problèmes récurrents rencontrés par les utilisateurs Linux / Debian / Xfce, afin de prioriser les intégrations les plus utiles, légères et compatibles avec les anciens ordinateurs.

## 1. Synthèse des références étudiées

| Référence | Forces retenues pour Lynx OS | Limites / éléments écartés |
|---|---|---|
| **Windows 11** | Barre centrée, menu Démarrer épingles + recherche, Snap Layouts (Win+Z, moitiés/quarts/tiers), réglages rapides (Win+A), Win+V presse-papiers, bureaux virtuels (Win+Ctrl+D/F4), cohérence thème clair/sombre. | Publicités, recommandations distantes, télémétrie, surcharge RAM élevée. |
| **macOS Tahoe (26)** | Matériaux Liquid Glass (réfraction, curseurs fluides, état actif accentué), Spotlight unifié (applis + fichiers + calculs + conversions), barre de menus globale, centre de contrôle compact avec curseurs son/luminosité, aperçu rapide (Quick Look), raccourcis Cmd. | Dépendance GPU stricte sans repli léger : Lynx OS conserve le repli Rofi et le mode performances automatique. |
| **GNOME** | Vue Activités épurée, 4 bureaux virtuels pilotés au clavier, barre supérieure discrète, navigation sans encombrement du bureau. | Composants lourds (Mutter/GJS) et personnalisation limitée sans extensions fragiles. |
| **KDE Plasma** | Recherche rapide (KRunner : calcul, conversions, fichiers, actions), centre de paramètres structuré, personnalisation fine des marges/dispositions. | Empreinte Qt/Plasma plus lourde à maintenir en parallèle de GTK/Xfce. |
| **COSMIC** | Outils système écrits en Rust (sécurité mémoire, démarrage instantané), tuilage intégré et ergonomique, architecture modulaire. | Compositeur Wayland natif encore lourd pour les anciens pilotes X11/GPU. |
| **Hyprland** | Dispositions de fenêtres flexibles (maître/pile, grille, colonnes, mode focus), marges (gaps) configurables, raccourcis fluides, animations calibrées. | Wayland uniquement ; Lynx OS transpose les dispositions et marges sur X11 via `linxos-ancrage` (0 Mo au repos). |
| **Linux Mint** | Expérience prête à l’emploi, instantanés simples (Timeshift), gestionnaire de mises à jour lisible, cohérence des outils locaux. | Pas de bascule multi-interfaces Windows/macOS/Expert/Lite. |
| **Zorin OS** | Sélecteur d’apparences familier, intégration fluide des exécutables Windows (`.exe`/`.msi`), transition sans friction. | Sélecteur complet réservé à une édition payante ; Lynx OS offre les quatre profils librement. |
| **CachyOS** | Optimisations mémoire/noyau (zram zstd, MGLRU, swappiness), réactivité du démarrage, outils de gestion de profils d’énergie. | Base Arch rolling plus exposée aux régressions que Debian 13 Trixie. |
| **MX Linux** | Suite d’outils graphiques compacts et autonomes (entretien, diagnostic, récupération, gestion du démarrage), compatibilité matériel ancien. | Identité visuelle plus traditionnelle. |
| **PowerToys** | FancyZones (dispositions avancées), Workspaces (sauvegarde/restauration d’espaces de travail), PowerToys Run (lanceur universel + convertisseur d’unités), aperçus rapides. | Exclusif Windows / .NET. |
| **Raycast** | Lanceur universel hors ligne ultra-rapide, calculatrice scientifique + conversions d’unités/bases, recherche de fichiers, actions système, gestion de fenêtres et presse-papiers unifié. | Composants propriétaires et fonctions cloud/IA ; Lynx OS implémente le cœur 100 % hors ligne en Rust. |
| **Alfred** | Rapidité locale absolue, préfixes clairs (`f ` fichiers, `> ` commandes, `=` calcul), zéro télémétrie, respect strict de la vie privée. | Exclusif macOS, propriétaire. |

## 2. Problèmes récurrents utilisateurs (GitHub, Reddit, forums Debian/Linux)

| Problème récurrent observé | Cause fréquente | Réponse dans Lynx OS |
|---|---|---|
| **Wi-Fi bloqué ou coupé après veille / redémarrage** | Blocage logiciel `rfkill`, gestion d’énergie Wi-Fi agressive, micrologiciels non libres absents. | Micrologiciels inclus dans l’ISO, détection `rfkill` soft/hard dans `linxos-diagnostic`, correctif sûr `wifi` dans `linxos-docteur --corriger`. |
| **Son muet ou perdu après mise à jour Debian / PipeWire** | Services utilisateur `pipewire` / `wireplumber` / `pipewire-pulse` inactifs ou sortie muette. | Vérification dédiée dans `linxos-diagnostic --etat` et relance sûre `audio` dans `linxos-docteur --corriger`. |
| **Espace Btrfs saturé / métadonnées / instantanés oubliés** | Accumulation d’instantanés ou métadonnées non équilibrées. | Purge automatique bornée, alerte disque dans `linxos-docteur`, affichage santé Btrfs dans `--materiel`, interface `linxos-restauration`. |
| **Ralentissements ou OOM sur anciens PC (1–4 Go RAM)** | Daemons résidents inutiles (`tumblerd` GStreamer/Poppler 17 Mo, `xfce4-clipman` 12 Mo, AT-SPI, arenas glibc, modules inutilisés). | Élagage `tumbler.rc`, `NO_AT_BRIDGE=1`, `MALLOC_ARENA_MAX=2`, remplacement presse-papiers par `linxos-clipd` (< 1 Mo C/Xlib opt-in), `linxos-moniteur` allégé, zram zstd + MGLRU + `systemd-oomd`. |
| **Démarrage lent après installation** | `ldconfig.service` déclenché au démarrage (1,3–2,0 s sur le chemin critique) faute de cache finalisé avant redémarrage. | Exécution de `ldconfig`, `journalctl --update-catalog` et `systemd-update-done` en fin d’installation avant l’instantané d’origine. |
| **Confidentialité des anciens journaux d’installation** | Anciennes images avec traçage Bash (`set -x`) ayant pu laisser un secret dans `/var/log/linxos-installation.log`. | Commande locale `linxos-diagnostic --journaux-anciens` qui contrôle droits et motifs sans jamais afficher de secret. |
| **Thèmes sombres incohérents sur menus/popups** | Menus Rofi/greffons codés en clair même lorsque le profil Windows ou macOS est en mode sombre. | Adaptation dynamique clair/sombre de `linxos-demarrer`, `linxos-reglages-rapides`, `linxos-menu-rapide`, `linxos-dispositions` et `linxos-verre` (`ctx.theme.dark`). |

## 3. Matrice de priorisation des fonctionnalités

Notation sur 5 (`5` = meilleur). Difficulté : `S` (faible), `M` (moyenne), `L` (élevée).

| Fonctionnalité | Utilité | Difficulté | RAM (repos / actif) | Taille disque | Productivité | Compat. vieux PC | Verdict sprint |
|---|---:|---:|---|---|---:|---:|---|
| **Optimisation RAM session + `tumbler.rc` + `linxos-moniteur` + Lite** | 5/5 | M | **−15 à −30 Mio** | −50 Ko | 4/5 | 5/5 | **Implémenté** |
| **Compression ISO `-Xbcj x86` + élagage thèmes non utilisés** | 5/5 | S | 0 | **−100 à −160 Mo ISO** | 3/5 | 5/5 | **Implémenté** |
| **Cache `ldconfig` + `systemd-update-done` fin d’installation** | 5/5 | S | 0 | 0 | 4/5 | 5/5 | **Implémenté** |
| **Lanceur universel hors ligne (fichiers + calcul scientifique + conversions unités/bases)** | 5/5 | M | 0 / ~10 Mio | +120 Ko | 5/5 | 5/5 | **Implémenté** |
| **Presse-papiers configurable `linxos-clipd` (C/Xlib, 3 profils, effacement privé)** | 5/5 | M | 0 (opt-in) / **< 1 Mio** | +30 Ko | 5/5 | 5/5 | **Implémenté** |
| **Mosaïque avancée (`grille`, `colonnes`, `focus`, marges) + sauvegarde d’espaces (`linxos-espaces`)** | 5/5 | M | 0 / < 1 Mio | +40 Ko | 5/5 | 5/5 | **Implémenté** |
| **Centre de contrôle `rust-glass` v2 (curseurs volume/luminosité, tuiles actives, mode sombre)** | 5/5 | M | 0 / GPU (repli Rofi 8 Mio) | +20 Ko | 4/5 | 5/5 (repli auto) | **Implémenté** |
| **Windows 11 clair/sombre intégral (Démarrer, Réglages rapides, Win+X, Snap, profils d’énergie)** | 5/5 | S | 0 / ~9 Mio | +10 Ko | 4/5 | 5/5 | **Implémenté** |
| **Aperçu rapide de fichiers hors ligne (`linxos-apercu`, Quick Look)** | 4/5 | S | 0 / ~15 Mio | +15 Ko | 4/5 | 5/5 | **Implémenté** |
| **Terminal déroulant avec profils (`linxos-terminal-profils`)** | 4/5 | S | 0 / terminal | +8 Ko | 4/5 | 5/5 | **Implémenté** |
| **Diagnostic matériel + contrôle anciens journaux + dépannage Wi-Fi/Audio (`linxos-diagnostic`, `linxos-docteur`)** | 5/5 | M | 0 / < 3 Mio | +35 Ko | 4/5 | 5/5 | **Implémenté** |
| **Centre Expert enrichi (énergie, espaces, mises à jour, diagnostic matériel, personnalisation)** | 5/5 | M | 0 / ~38 Mio | +15 Ko | 5/5 | 5/5 | **Implémenté** |
| **Dock macOS avec agrandissement dynamique natif** | 4/5 | L | +8 à +20 Mio | +500 Ko | 3/5 | 3/5 | **Planifié** (nécessite mesure GPU/CPU) |
| **Snap Layouts au survol du bouton Agrandir (XFWM)** | 4/5 | L | +2 à +5 Mio | +100 Ko | 4/5 | 4/5 | **Planifié** (limitation X11/XFWM4) |
| **Mission Control animé façon Tahoe** | 3/5 | L | +15 à +30 Mio | +1 Mo | 3/5 | 2/5 | **Planifié** (coût GPU/RAM à évaluer) |
| **Export ISO de secours (façon MX Snapshot)** | 4/5 | L | 0 / disque | +2 Go temp | 4/5 | 4/5 | **Planifié** |
