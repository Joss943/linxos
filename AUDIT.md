# Audit des sessions, coûts et mesures

## Avant sprint — CI de référence

Les fichiers de référence proviennent de l’artefact GitHub Actions `apercu-linxos` du run `49141335557` (`test/v0.4`, pas `main`). L’aperçu exécute une session X11 sous Xvfb et somme les PSS des processus de l’utilisateur.

| Interface | PSS publié par l’ancien workflow (Mo) | Xvfb compris dans le total (Mo) | PSS hors Xvfb recalculé (Mo) | Moniteur inclus? | Interprétation |
|---|---:|---:|---:|---|---|
| Expert | 199 | 100 | 99 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique. |
| Windows 11 | 240 | 104 | 136 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique. |
| macOS Tahoe | 237 | 108 | 129 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique; un wrapper de menu global ajoute 15 Mo PSS. |
| Lite | 176 | 102 | 74 | Oui, 8 Mo PSS dans cet artefact | Mesure non modifiée, gardée comme garde-fou de démarrage. |

La valeur « hors Xvfb » correspond à une somme des PSS processus et non à la mémoire physique totale consommée par un PC. Elle ne s’aligne pas sur les chiffres `free -m` du test QEMU ni sur les anciennes valeurs arrondies du README (70/220/290/345 Mo). Les séries sont présentées séparément.

## QEMU de référence

Run test ISO/QEMU `49139510310`, `test/v0.4` :

| Configuration | `free -m` used / available | Somme PSS des processus | Observation |
|---|---:|---:|---|
| BIOS, VM 384 Mo, Windows, session ouverte | 214 / 121 Mo | 144 Mo | 90 Mo de swap actif. Forte pression mémoire, pas directement comparable à la machine réelle. |
| UEFI, VM 4 Go, session Windows | 666 / 3 247 Mo | 318 Mo | Pas de swap; `systemd-analyze` annonce 5,050 s dans le journal docteur. |
| BIOS, installation chiffrée, VM 3 Go, session macOS | 572 / 2 403 Mo | 325 Mo | Aucun swap; 43,803 s inclut le démarrage chiffré et n’est pas comparable au temps Windows. |

Les processus Xorg, le cache noyau, l’hyperviseur et l’écran greeter changent le total. Le workflow aperçu ne représente pas ce QEMU.

## Mesures intermédiaires

Le [test complet de référence](https://github.com/Joss943/linxos/actions/runs/49346582679) a utilisé l’[ISO 49176075754](https://github.com/Joss943/linxos/actions/runs/49176075754). Ces deux exécutions forment la référence des mesures d’installation et de la limite de taille. Le test plus ancien de la v0.4 ci-dessus donne un point de comparaison distinct.

| Composant | Mesure | Alternative ou essai | Décision |
|---|---|---|---|
| ISO | 1 039 368 secteurs de 2 048 octets, soit 2 128 625 664 octets | [Image intermédiaire](https://github.com/Joss943/linxos/actions/runs/49344755276) avec le panneau, 2 149 466 112 octets (+0,98 %) | Plafond de 2 341 488 230 octets pour le candidat complet |
| Installation | 197 s en mode graphique, détection par intervalles de 15 s. 179 s chiffrée | Extraction parallèle sur une source SquashFS | Comparer chaque mode à sa propre référence |
| Services UEFI | Démarrage 5,527 s dont 2,277 s noyau et 3,249 s espace utilisateur. ldconfig prend 1,291 s sur le chemin critique | Cache des bibliothèques avant redémarrage à évaluer | Conserver la régénération tant que son intégrité hors ligne n’est pas garantie |
| Gestionnaire réseau | NetworkManager démarre en 113 ms sur ce chemin | iwd non testé | Maintenir le partage de connexion et les profils VPN |
| Écran de connexion Windows | 111 Mio PSS dans [le témoin](https://github.com/Joss943/linxos/actions/runs/49344224510) | 73 Mio dans [la variante Cairo](https://github.com/Joss943/linxos/actions/runs/49348130976), soit 38 Mio de moins (34,2 %) | Désactiver GL seulement dans ce processus GTK 3. La session garde son accélération |
| Moniteur | 4 Mio PSS dans Expert, absent en automatique sous Windows et macOS | Affichage et masquage manuels vérifiés sous Xvfb | Garder les préférences persistantes |
| Calcul et réglages | Rofi ouvert sur un calcul, 11 Mio PSS. Panneau de 440 px sous Windows, 9 Mio. Repli macOS, 8 Mio | Le mode test rust-glass a utilisé 152 Mio PSS sur Vulkan logiciel | Réserver rust-glass aux GPU compatibles, sans lancement automatique sur le rendu logiciel |
| Mémoire installée | UEFI Windows au repos, 714 Mio utilisés et 316 Mio PSS. macOS chiffré, 559 Mio et 322 Mio PSS | Le BIOS à 384 Mio affiche une session à 204 Mio utilisés et 140 Mio PSS avec plusieurs services en échec | Le démarrage de cette VM ne qualifie pas 384 Mio comme configuration recommandée |
| zram | BIOS à 384 Mio, 22,4 Mio de données compressées à 3,6 Mio, 5,2 Mio alloués | LZ4 et z3fold non comparés | Conserver zstd. La taille configurée dépend de la mémoire de la VM |
| Stockage | Le montage de la référence indique Btrfs, noatime, zstd niveau 1 et discard asynchrone | compress-force non testé | Conserver la stratégie éprouvée par le test de restauration |
| Audio, horloge, DNS et Wi-Fi | Le diagnostic hors ligne interroge la session et les politiques configurées | Aucune mesure de latence PipeWire ou DNS sur matériel physique | Ne pas modifier les réglages à partir des seuls résultats de la VM |
| Défense du poste | La règle de refus par défaut est présente après restauration. Trois occurrences du secret fictif dans le journal de l’installation chiffrée de référence | Vérifier le fichier privé avant toute extraction des marqueurs de durée | Conserver AppArmor, les protections du noyau et le démarrage signé, sans présumer une validation physique |

### Limites du protocole

Les tests emploient des machines GitHub différentes. Le délai de saisie du mot de passe de la VM chiffrée fait partie des 43,942 s mesurées au démarrage. La phase d’installation chiffrée utilise le moteur sur un disque virtuel monté par le runner. L’installation graphique se déroule dans la VM. Les deux chronomètres couvrent donc des opérations différentes.

Les anciens aperçus tronquent chaque processus au Mio avant la somme. La nouvelle sonde garde aussi les Kio avant addition. Les mesures de la session Xvfb, des programmes du système installé et de la mémoire utilisée par le noyau ne doivent pas être confondues. La nouvelle séparation par cgroup compte les services de system.slice et init.scope en excluant LightDM et user.slice. Elle exclut aussi la mémoire du noyau. Aucun chiffre avant/après de ce sous-ensemble ne peut être extrapolé depuis les anciens totaux.

## Candidat complet 5cdff20

L’[ISO 49351614955](https://github.com/Joss943/linxos/actions/runs/49351614955) compte 1 130 496 secteurs, soit 2 315 255 808 octets. L’augmentation de 186 630 144 octets représente **8,77 %**. La marge par rapport au plafond est de 26 232 422 octets. Le journal de construction confirme les blocs SquashFS de 1 Mio, le trousseau Brave et les quatre applications graphiques. Cette comparaison inclut les changements de logiciels et de compression.

L’[aperçu 49351614318](https://github.com/Joss943/linxos/actions/runs/49351614318) vérifie les associations HTML, HTTP, HTTPS, DOCX, XLSX et PPTX dans quatre sessions. Il a capturé les fenêtres des trois programmes ArtCraft et le clic du dernier bouton du panneau macOS, en haut à droite aux coordonnées 1388, 36, sur une surface de 520 × 452 px. Le rendu logiciel forcé du panneau a utilisé 156 Mio PSS, le repli Rofi macOS 8 Mio, le panneau Windows 9 Mio et Spotlight ouvert 10 Mio. Le rendu logiciel reste réservé au test. Les deux captures Lite de ce premier essai étaient visuellement vides malgré la présence des processus, d’où une vérification complémentaire.

Les chiffres de l’image concernent la branche de développement, avant publication. Le contrôle initial de disque de ce lancement avait suivi le lien de Brave hors de la racine de la VM. La validation QEMU de l’image est suivie [séparément](https://github.com/Joss943/linxos/actions/runs/49406426186).

## Contrôle des quatre profils

Le [second aperçu](https://github.com/Joss943/linxos/actions/runs/49406800955) isole le serveur X de Lite et contrôle les couleurs et la différence des deux images. La [fenêtre de Thunar](web/img/8-lite-fenetre.png) est visible. Le script de session Lite est identique à celui de la branche principale. Le changement de serveur X rend la consommation avec Xvfb particulièrement sensible au protocole.

| Profil | Somme PSS de la session, Kio | Avec Xvfb, Kio | Somme des valeurs tronquées hors Xvfb, Mio |
|---|---:|---:|---:|
| Expert | 107 483 | 201 403 | 100 |
| Windows 11 | 146 332 | 253 754 | 132 |
| macOS Tahoe | 136 134 | 243 936 | 125 |
| Lite | 78 948 | 147 626 | 74 |

L’aperçu confirme la grille de 440 px des deux panneaux Rofi, le calcul avec copie du résultat, le coût de 156 Mio PSS du panneau rust-glass en rendu logiciel forcé et les 73 Mio de l’écran de connexion Windows.

## Système installé dans QEMU avant le changement d’icônes

Le [test complet de l’image 5cdff20](https://github.com/Joss943/linxos/actions/runs/49406426186) a réussi. Le fichier `temps.txt` donne 122 s en graphique et 84 s pour le moteur chiffré lancé sur l’hôte. Les deux journaux d’étapes confirment l’extraction SquashFS parallèle. L’intervalle entre les marqueurs 5 et 77 est de 71 s dans la VM et de 52 s pour le moteur chiffré. Le [bilan](BILAN.md) compare désormais la référence au dernier candidat.

| Configuration | État | RAM utilisée / disponible, Mio | Échange utilisé, Mio | PSS des services, Kio | PSS de la partie graphique, Kio |
|---|---|---:|---:|---:|---:|
| Windows UEFI 4 Gio | Connexion | 533 / 3 382 | 0 | 52 222 | 159 077 |
| Windows UEFI 4 Gio | Session | 696 / 3 219 | 0 | 52 413 | 271 204 |
| Windows BIOS 384 Mio | Connexion | 171 / 166 | 14 | 21 034 | 142 436 |
| Windows BIOS 384 Mio | Session | 210 / 127 | 78 | 21 823 | 122 879 |
| macOS chiffré 3 Gio | Connexion | 524 / 2 454 | 0 | 55 103 | 248 467 |
| macOS chiffré 3 Gio | Session | 573 / 2 404 | 0 | 57 143 | 273 449 |

La [sonde](tests/sonde-memoire.sh) enregistre `free -m`, les PSS et `systemd-analyze`. Les PSS de la partie graphique incluent les processus de l’utilisateur, Xorg et LightDM. Le compositeur picom est inactif sur les trois VM. Les services en échec sur la VM à 384 Mio sont `init.scope`, `ldconfig.service`, `linxos-ecran-connexion.service` et `systemd-resolved.service`. Aucun service en échec dans les deux autres sessions. Le test signale une horloge non synchronisée sur les trois VM.

Le scénario de restauration a produit les trois marqueurs `LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK` et `LYNX_RESTAURATION_OK`. Le volume des instantanés est monté, la politique d’entrée refuse par défaut et la commande de version indique Brave Origin 159.1.101.63. Le contrôle des permissions et de l’absence du secret de test a réussi dans les deux installations.

## Contrôle des thèmes d’icônes avant allègement

Le [test du commit 2fdfabd](https://github.com/Joss943/linxos/actions/runs/49412634515) vérifie le thème Xfce, les paramètres de Rofi et le chargement des icônes de dossier, de terminal et de corbeille dans GTK. Voir les [thèmes et les variantes](docs/icones.md).

| Profil | Session seule, Kio | Avec Xvfb, Kio | Session seule, Mio |
|---|---:|---:|---:|
| Expert | 106 195 | 208 471 | 103,7 |
| Windows 11 | 130 376 | 251 703 | 127,3 |
| macOS Tahoe | 135 255 | 266 928 | 132,1 |
| Lite | 78 909 | 146 792 | 77,1 |

## ISO 2fdfabd et validation du 15 décembre 2026

Le [journal de construction et les essais QEMU](https://github.com/Joss943/linxos/actions/runs/49412634907) concernent la même ISO de 1 130 904 secteurs. Les révisions des trois thèmes et l’empreinte de l’image téléchargée correspondent au journal de construction. Le fichier mesure 2 316 091 392 octets, soit 835 584 de plus que le premier candidat complet. Le panneau rust-glass du dernier aperçu utilise 150 Mio PSS avec le rendu logiciel forcé. La grille de repli macOS utilise 8 Mio.

| VM | État | RAM utilisée / disponible, Mio | Échange utilisé, Mio | PSS des services, Kio | PSS graphique, Kio |
|---|---|---:|---:|---:|---:|
| Windows UEFI 4 Gio | Connexion | 543 / 3 372 | 0 | 52 116 | 158 904 |
| Windows UEFI 4 Gio | Session | 687 / 3 227 | 0 | 52 337 | 272 379 |
| Windows BIOS 384 Mio | Connexion | 155 / 182 | 10 | 29 728 | 121 827 |
| macOS chiffré 3 Gio | Connexion | 533 / 2 445 | 0 | 55 207 | 245 877 |
| macOS chiffré 3 Gio | Session | 569 / 2 408 | 0 | 57 284 | 272 170 |

La capture BIOS à 384 Mio montre l’écran verrouillé. La sonde n’a pas relevé de session ouverte. Les sessions UEFI et chiffrée ne signalent aucun service en échec. La synchronisation de l’heure est en attente dans les deux cas et les mises à jour automatiques ont été désactivées dans le scénario chiffré. Le pare-feu, la restauration et le diagnostic ont passé les contrôles. Les intervalles de copie entre les marqueurs 5 et 77 mesurent 63 s en graphique et 48 s en mode chiffré.

Les deux reconstructions précédentes [c5dbe4f](https://github.com/Joss943/linxos/actions/runs/49406427953) et [950e563](https://github.com/Joss943/linxos/actions/runs/49406801096) avaient donné respectivement 121 et 106 s pour l’installation graphique, 95 et 79 s pour l’installation chiffrée, 6,883 et 5,964 s pour le démarrage UEFI. Les versions des paquets et les machines virtuelles changent entre les essais. Aucun de ces écarts ne mesure à lui seul l’effet d’un thème.

## Préversion 0.5.0 bêta 1 en un fichier

Les [tests de l’ISO 611db6c](https://github.com/Joss943/linxos/actions/runs/49423963703) et l’[aperçu des quatre sessions](https://github.com/Joss943/linxos/actions/runs/49423962575) ont réussi le 15 décembre 2026. Le journal de construction indique 941 160 secteurs de 2 048 octets, soit 1 927 495 680 octets. La suppression de 15 grands fonds facultatifs et la reconstruction font gagner 388 595 712 octets par rapport à 2fdfabd (16,78 %). Les essais incluent la restauration après panne volontaire, le pare-feu, le diagnostic et la vérification du journal privé.

| Interface | Session, Kio PSS | Avec Xvfb, Kio PSS | Session, Mio PSS |
|---|---:|---:|---:|
| Expert | 106 076 | 207 734 | 103,6 |
| Windows 11 | 130 281 | 257 019 | 127,2 |
| macOS Tahoe | 135 393 | 246 388 | 132,2 |
| Lite | 79 564 | 148 387 | 77,7 |

| Système installé, session ouverte | RAM utilisée / disponible, Mio | Échange utilisé, Mio | PSS des services, Kio | PSS graphique, Kio | Démarrage |
|---|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio | 679 / 3 234 | 0 | 52 441 | 272 240 | 5,907 s |
| Windows BIOS 1 Gio | 404 / 561 | 23 | 36 869 | 243 548 | 5,584 s |
| Windows BIOS 384 Mio | 196 / 138 | 82 | 22 348 | 112 233 | 5,511 s |
| macOS chiffré 3 Gio | 549 / 2 426 | 0 | 57 194 | 272 458 | 43,579 s |

La durée du démarrage chiffré inclut l’attente de saisie. À 384 Mio, la sonde a relevé une session sans produire de bilan complet. La configuration reste déconseillée. À 1 Gio, le test confirme l’ouverture du bureau et le diagnostic, sans mesurer la fluidité des applications. Les durées de copie entre les étapes 5 et 77 sont de 81 s pour l’installation graphique et 62 s pour le moteur chiffré.

| Windows 11 dans QEMU, 4 Gio | macOS dans QEMU, 3 Gio et disque chiffré |
|---|---|
| ![Bureau Windows installé](docs/captures/gui-uefi-session.png) | ![Bureau macOS installé](docs/captures/chiffre-3-session-macos.png) |

## Sprint R&D, Polish et Optimisation RAM — commit `621fe71`

Validations complètes sur le même commit `621fe71` (`sprint-polish` → `review`) :
- **Aperçu Xvfb des quatre profils** : [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940) (16 min 19 s, vert)
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`49659140375`](https://github.com/Joss943/linxos/actions/runs/49659140375) (21 min 46 s, vert) — `2 055 536 640` octets (`1 003 680` secteurs de 2 048 octets, 1,914 Gio), SHA-256 `4fb3e173eb4a3883be8dbb9b1f4a971d1525c42ecc3146a693c2b47f9a6710f2`, torrent `btih=8b8f9aac678d3a308bf4c88f847bb110fc9a9a19` (981 pièces de 2 Mio).
- **Batterie QEMU complète** : [`49663364476`](https://github.com/Joss943/linxos/actions/runs/49663364476) (30 min 45 s, vert) — installation graphique **91 s**, installation chiffrée **71 s**, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `49659182940`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Final `621fe71` (`49659182940`) | Avec Xvfb | Écart |
|---|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | **100 609 Kio (98,3 Mio)** | 193 873 Kio | **−5,3 Mio (−5,2 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | **107 373 Kio (104,9 Mio)** | 201 960 Kio | **−22,4 Mio (−17,6 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | **124 269 Kio (121,4 Mio)** | 218 733 Kio | **−10,9 Mio (−8,2 %)** |
| Lite | 79 564 Kio (77,7 Mio) | **76 258 Kio (74,5 Mio)** | 144 336 Kio | **−3,2 Mio (−4,1 %)** |

Mesures complémentaires de `49659182940` :
- Écran de connexion (`greeter`) : **66–67 Mio PSS** (contre 72–73 Mio en bêta 1 et 111 Mio en v0.4).
- `linxos-notifyd` : **0 Kio au repos**, `3 670 Kio` actif ; `linxos-clipd` (opt-in) : **337 Kio PSS**.
- `xfdesktop` Windows : `librsvg-2.so` absent grâce aux icônes PNG 48×48 `We10X/places/48/user-trash.png`.
- `tumblerd` : `2 867 Kio` (contre `5 156 Kio` avant détournement des greffons désactivés) ; `gvfs-afc-volume-monitor` absent (`0 Kio`).
- `rust-glass` (Vulkan logiciel forcé pour test) : `152 Mio PSS` (139 Mio sur `49651672824`) ; repli Rofi macOS : `8 Mio` ; grille Windows : `9 Mio` ; Spotlight Rofi : `10 Mio`.

### Système installé dans QEMU (`49663364476`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **537** / 3 378 | 0 | 52 628 | **139 458** | **187** | 6,052 s *(5,407 s sur `49655210827`)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **631** / 3 283 | 0 | 54 297 | **231 621** | **279** | — |
| Windows BIOS 1 Gio — Connexion | **330** / 636 | 0 | 52 874 | **139 867** | **188** | 5,969 s *(5,374 s sur `49655210827`)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **441** / 525 | **0** | 55 218 | 245 079 | 293 | — |
| Windows BIOS 384 Mio — Connexion | **161** / 176 | 19 | 29 589 | **109 004** | **135** | 6,042 s *(5,307 s sur `49655210827`)* |
| macOS chiffré 3 Gio — Connexion | **465** / 2 512 | 0 | 54 186 | **187 096** | **235** | 44,704 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **527** / 2 450 | 0 | 57 555 | **234 833** | **285** | — |

Observations clés :
- **Gains vérifiés dans QEMU** : `light-locker` absent (0 Mio contre 9–11 Mio), `pipewire`/`wireplumber`/`pipewire-pulse` absents sous `lightdm` à l’écran de connexion (−18 à −64 Mio utilisés à la connexion), `lxpolkit` réduit à 6 Mio (contre 8–11 Mio), `xfdesktop` réduit à 23 Mio (contre 26 Mio), `tumblerd` à 2 Mio, `systemd-journald` à 4 Mio.
- **Compositeur `picom`** : actif sur UEFI 4 Gio et BIOS 1 Gio (seuil installateur `< 2,5 Go` corrigé) tout en consommant **−48 Mio utilisés / −40,6 Mio PSS** par rapport à la bêta 1 sur UEFI 4 Gio ; automatiquement coupé sur BIOS 384 Mio par la garde `< 750 Mo` de `linxos-compositeur`.
- **Variance hôte CI** : les temps de démarrage varient entre `5,407 s` (`49655210827`) et `6,052 s` (`49663364476`) selon la charge du runner GitHub (noyau 2,37 s vs 2,78 s) ; aucun service en échec sur UEFI 4 Gio, BIOS 1 Gio et macOS chiffré 3 Gio. À 384 Mio, la session ne s’est pas confirmée sur ce tir (configuration toujours déconseillée).

## Vague 2 — Intelligence locale, fidélité native Windows 11 / macOS Tahoe et optimisation (`55665df` / `4a24e5f`)

Validations complètes sur `sprint-v2` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`49898062112`](https://github.com/Joss943/linxos/actions/runs/49898062112) (18 min 55 s, vert) — inclut les tests unitaires Rust `cargo test --offline` sur `linxos-lanceur` (`linxos-calcul-mode`) et `linxos-diagnostic`, ainsi que la mesure du nouveau panneau Windows 11 natif C/GTK3 `linxos-rapide`.
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`49896949334`](https://github.com/Joss943/linxos/actions/runs/49896949334) (17 min 07 s, vert) — **`2 055 536 640` octets** (1,914 Gio, **+0 octet** par rapport à la vague 1), SHA-256 `4f1b57c731c9d36e8146236cebc2faedb015098c180b5ffda1c5ab3fc22493df`, `.torrent` SHA-256 `587826e4c5de2461b013608acf245e73c2c93e755f6f0d699e456d2fd28ee219`, `btih=71a770702245648b9be0a77d02aa955f82ddba2a` (981 pièces de 2 Mio).
- **Batterie QEMU complète** : [`49900600504`](https://github.com/Joss943/linxos/actions/runs/49900600504) (23 min 39 s, vert) — installation graphique **92 s**, installation chiffrée **64 s**, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `49898062112`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 2 (`49898062112`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | **101 421 Kio (99,0 Mio)** | 195 400 Kio | **−4,6 Mio (−4,4 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | **106 906 Kio (104,4 Mio)** | 201 215 Kio | **−22,8 Mio (−17,9 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | **123 028 Kio (120,1 Mio)** | 217 238 Kio | **−12,1 Mio (−9,2 %)** |
| Lite | 79 564 Kio (77,7 Mio) | **76 168 Kio (74,4 Mio)** | 144 664 Kio | **−3,3 Mio (−4,3 %)** |

Mesures complémentaires (`49898062112`) :
- Panneau Windows 11 natif C/GTK3 `linxos-rapide` (`Win+A`, grille 3×3 + curseur volume/luminosité + barre énergie) : **0 Kio au repos**, **12 Mo PSS** ouvert (`440 px`, `GDK_GL=disable`).
- `linxos-notifyd` : **0 Kio au repos**, `3 617 Kio` actif ; `linxos-clipd` (opt-in) : **339 Kio PSS**.
- `rust-glass` 0.4.0 (Vulkan logiciel forcé en CI) : `153 Mo PSS` ; repli Rofi macOS : `8 Mo PSS` ; Spotlight Rofi : `9 Mo PSS` ; `linxos-taches` : `15–16 Mo PSS` ; `greeter` : `66–67 Mo PSS`.

### Système installé dans QEMU (`49900600504`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **545** / 3 370 | 0 | 53 202 | **139 281** | **187** | **5,451 s** *(2,381 + 3,070)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **640** / 3 275 | 0 | 54 877 | **231 606** | **279** | — |
| Windows BIOS 1 Gio — Connexion | **340** / 627 | 0 | 52 670 | **139 377** | **187** | **5,767 s** *(2,696 + 3,071)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **423** / 543 | **0** | 55 122 | **231 418** | **279** | — |
| Windows BIOS 384 Mio — Connexion | **161** / 176 | 19 | 31 198 | **101 663** | **129** | **5,304 s** *(2,558 + 2,746)* |
| macOS chiffré 3 Gio — Connexion | **481** / 2 497 | 0 | 53 732 | **209 829** | **257** | 45,616 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **528** / 2 449 | 0 | 57 259 | **234 609** | **285** | — |

Observation honnête sur `setupcon --save-only` : `console-setup.service` reste à `598–713 ms` dans les journaux `systemd-analyze blame` (`49900600504`), comparable aux runs précédents. Le gain global de démarrage UEFI (`5,451 s` contre `5,907 s` en bêta 1, soit **−456 ms / −7,7 %**) provient de l’ensemble de la chaîne système déjà allégée, pas uniquement du pré-cache `setupcon`.

## Vague 3 — Correctifs terrain (installateur, Windows 11 sans menu GNOME, Xlib natif, fonds sombres et compatibilité, `f29fc63`)

Validations complètes sur `sprint-v3` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50493543224`](https://github.com/Joss943/linxos/actions/runs/50493543224) (16 min 29 s, vert) — inclut les nouveaux garde-fous Windows 11 sans menu GNOME (`Super_L`/`Super_R`/`Win+Tab`, test `session-init`, redirection `linxos-activites`), la validation Xlib natif `linxos-ancrage toutes-fenetres`, les 15 nouveaux `.desktop` dans `tests/diagnostic.sh`, et les captures des nouveaux fonds sombres Windows 11 / macOS Tahoe, Vue des tâches (`5t`) et Mission Control (`6k`).
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50493562206`](https://github.com/Joss943/linxos/actions/runs/50493562206) (17 min 20 s, vert) — **`2 059 567 104` octets** (1,918 Gio, soit **+4,0 Mio** seulement malgré `exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, `sound-theme-freedesktop`, les polices Office `fonts-liberation` / `carlito` / `caladea` et les fonds sombres ; reste sous 2 Gio pour téléchargement direct + WebSeed `.torrent`). SHA-256 ISO `95d56fa9e301812e9e1fd3103e29d7e494bfa6e7724ac4a7c14d6ddc16baab8b`, `.torrent` SHA-256 `f431e4aa477e86f38096128a0352942e72500f3acc56aed48717e454a42b37bc`, `btih=25df5aa2443251902f8ec30f258acbd6bc280f2b` (983 pièces de 2 Mio).
- **Batterie QEMU complète** : [`50495941978`](https://github.com/Joss943/linxos/actions/runs/50495941978) (21 min 27 s, vert) — installation graphique **92 s**, installation chiffrée **56 s** (nouveau record), vérification de purge complète de `linxos-installation.service` et `linxos-eject-live`, pré-application vérifiée de Windows 11 et de ses nouveaux boutons barre des tâches avant le premier boot, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `50493543224`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 2 (`49898062112`) | Vague 3 (`50493543224`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 421 Kio (99,0 Mio) | **101 990 Kio (99,6 Mio)** | 195 510 Kio | **−4,0 Mio (−3,9 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | 106 906 Kio (104,4 Mio) | **107 020 Kio (104,5 Mio)** | 200 708 Kio | **−22,7 Mio (−17,8 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 123 028 Kio (120,1 Mio) | **123 410 Kio (120,5 Mio)** | 216 999 Kio | **−11,7 Mio (−8,9 %)** |
| Lite | 79 564 Kio (77,7 Mio) | 76 168 Kio (74,4 Mio) | **76 204 Kio (74,4 Mio)** | 144 448 Kio | **−3,3 Mio (−4,2 %)** |

Mesures complémentaires (`50493543224`) :
- Panneau Windows 11 natif C/GTK3 `linxos-rapide` : **0 Kio au repos**, **12 Mo PSS** ouvert (`440 px`).
- `linxos-notifyd` : **0 Kio au repos**, `3 692 Kio` actif ; `linxos-clipd` (opt-in) : **325 Kio PSS**.
- `rust-glass` 0.4.0 (Vulkan logiciel forcé en CI) : `148 Mo PSS` ; repli Rofi macOS : `8 Mo PSS` ; Spotlight Rofi : `9 Mo PSS` ; `linxos-taches` : `15 Mo PSS` ; `greeter` : `66–67 Mo PSS`.
- Aucun processus permanent ajouté par les 4 nouveaux outils (`linxos-cle-secours`, `linxos-partage-local`, `linxos-demarrage`, `80-linxos-profil-ssid`) ni par les paquets de compatibilité (`exfatprogs`, `ntfs-3g`, `mtp-tools`, `gparted`, `file`, polices Office) : **0 Kio au repos**.

### Système installé dans QEMU (`50495941978`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **529** / 3 384 | 0 | 53 040 | **139 469** | **187** | **5,088 s** *(2,282 + 2,805)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **633** / 3 280 | 0 | 54 516 | **230 422** | **278** | — |
| Windows BIOS 1 Gio — Connexion | **337** / 627 | 0 | 52 890 | **139 273** | **187** | **5,086 s** *(2,146 + 2,939)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **423** / 541 | **0** | 55 142 | **232 009** | **280** | — |
| Windows BIOS 384 Mio — Connexion | **166** / 169 | 17 | 23 593 | **119 704** | **139** | **4,927 s** *(2,162 + 2,764)* |
| macOS chiffré 3 Gio — Connexion | **490** / 2 486 | 0 | 55 722 | **227 690** | **276** | 42,697 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **531** / 2 444 | 0 | 56 731 | **234 876** | **284** | — |

Observations notables sur `50495941978` :
- **Démarrage UEFI en `5,088 s`** (et BIOS 1 Gio en `5,086 s`, BIOS 384 Mio en `4,927 s`) : **−819 ms (−13,9 %)** par rapport à `0.5.0-beta.1` (`5,907 s`).
- **Session Windows UEFI 4 Gio à `633 Mio utilisés` / `230 422 Kio` PSS graphique** (`picom` actif) : **−46 Mio utilisés** et **−41,8 Mio PSS** par rapport à `0.5.0-beta.1` (`679 Mio` / `272,2 Mio` sans `picom`).
- **Installation chiffrée LUKS2 en `56 s`** (−39,8 % vs `93 s` en bêta 1, −68,7 % vs `179 s` en v0.4).

## Vague 4 — Centre de notifications + Calendrier Fluent C/GTK3, finitions CSS, coins chauds Expert (`f62a648`)

Validations complètes sur `sprint-v4` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50500246286`](https://github.com/Joss943/linxos/actions/runs/50500246286) (16 min 57 s, vert) — inclut la mesure du nouveau Centre de notifications + Calendrier Windows 11 natif C/GTK3 (`linxos-rapide --notifications` clair & sombre `5s`/`5u`), la mesure du démon de coins chauds C/Xlib opt-in (`linxos-coins`, `341 Kio`), les tests `linxos-terminal-profils`, la vérification du nom `Centre de contrôle` et de `Son · 50%` sur `rust-glass` (`6i`) et `cargo test --offline`.
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50500268043`](https://github.com/Joss943/linxos/actions/runs/50500268043) (18 min 57 s, vert) — **`2 059 567 104` octets** (1,918 Gio, **+0 octet** vs Vague 3, toujours `< 2 Gio` pour téléchargement direct + WebSeed `.torrent`). SHA-256 ISO `1000234ac7ba2e7efdbcc953021307a77794bc20ff35bb8697f2521bf501fa3a`, `.torrent` SHA-256 `3101694e1de56ae78e20a91b9065ee71dce0722616c652e40a2dd81b453dbb3c`, `btih=03991abd50a366f4bf8a2a6e9a00efc6c2329400` (983 pièces de 2 Mio).
- **Batterie QEMU complète** : [`50502334704`](https://github.com/Joss943/linxos/actions/runs/50502334704) (23 min 20 s, vert) — installation graphique **91 s**, installation chiffrée **65 s**, **démarrage UEFI sous les 5 secondes (`4,853 s`)**, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, AppArmor actif, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `50500246286`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 3 (`50493543224`) | Vague 4 (`50500246286`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 990 Kio (99,6 Mio) | **101 444 Kio (99,1 Mio)** | 195 083 Kio | **−4,5 Mio (−4,4 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | 107 020 Kio (104,5 Mio) | **105 925 Kio (103,4 Mio)** | 200 584 Kio | **−23,8 Mio (−18,7 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 123 410 Kio (120,5 Mio) | **124 102 Kio (121,2 Mio)** | 218 700 Kio | **−11,0 Mio (−8,3 %)** |
| Lite | 79 564 Kio (77,7 Mio) | 76 204 Kio (74,4 Mio) | **76 325 Kio (74,5 Mio)** | 145 519 Kio | **−3,2 Mio (−4,1 %)** |

Mesures complémentaires (`50500246286`) :
- Centre de notifications + Calendrier Windows 11 natif C/GTK3 (`linxos-rapide --notifications`, `Win+N`) : **0 Kio au repos**, **12 Mo PSS** ouvert (`404 px`, deux cartes Fluent flottantes, zéro coin noir).
- Panneau de réglages rapides Windows 11 natif C/GTK3 (`linxos-rapide`, `Win+A`) : **0 Kio au repos**, **12 Mo PSS** ouvert (`440 px`).
- Coins chauds Expert C/Xlib (`linxos-coins`, opt-in, désactivé par défaut) : **0 Kio** par défaut, **341 Kio PSS** une fois activé.
- `linxos-notifyd` : **0 Kio au repos**, `3 650 Kio` actif ; `linxos-clipd` (opt-in) : **333 Kio PSS**.
- `rust-glass` 0.4.0 (Vulkan logiciel forcé en CI) : `154 Mo PSS` ; repli Rofi macOS : `8 Mo PSS` ; Spotlight Rofi : `9 Mo PSS` ; `linxos-taches` : `16 Mo PSS` ; Centre Expert : `40 Mo PSS` ; `greeter` : `66–67 Mo PSS`.

### Système installé dans QEMU (`50502334704`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **529** / 3 384 | 0 | 52 867 | **139 491** | **187** | **4,853 s** *(2,295 + 2,558)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **625** / 3 288 | 0 | 54 466 | **232 129** | **279** | — |
| Windows BIOS 1 Gio — Connexion | **333** / 631 | 0 | 52 700 | **139 465** | **187** | **5,169 s** *(2,277 + 2,891)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **433** / 531 | **0** | 54 310 | **232 774** | **280** | — |
| Windows BIOS 384 Mio — Connexion | **163** / 172 | 20 | 29 141 | **107 923** | **133** | **4,777 s** *(2,278 + 2,498)* |
| macOS chiffré 3 Gio — Connexion | **471** / 2 505 | 0 | 53 650 | **197 814** | **245** | 42,106 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **529** / 2 447 | 0 | 57 081 | **234 495** | **284** | — |

Observations clés sur `50502334704` :
- **Nouveau record de démarrage UEFI en `4,853 s`** (et BIOS 384 Mio en `4,777 s`, BIOS 1 Gio en `5,169 s`) : **−1,054 s (−17,8 %)** par rapport à `0.5.0-beta.1` (`5,907 s`), franchissant la barre des 5 secondes et dépassant l’objectif de −15 %.
- **Nouveau record mémoire Windows UEFI 4 Gio à `625 Mio utilisés`** (`picom` actif) : **−54 Mio utilisés** par rapport à `0.5.0-beta.1` (`679 Mio` sans `picom`), avec `0 Mio` d’échange.
- **Session macOS chiffrée 3 Gio à `529 Mio utilisés`** : **−20 Mio utilisés** et **−38,0 Mio PSS graphique** par rapport à `0.5.0-beta.1` (`549 Mio` / `272,5 Mio`), `0 Mio` d’échange.
- **Windows 11 au repos sous Xvfb à `103,4 Mio`** : **−23,8 Mio (−18,7 %)** par rapport à `0.5.0-beta.1` (`127,2 Mio`).

## Vague 5 — Menu Démarrer Windows 11 & Spotlight macOS Tahoe natifs C/GTK3 avec aperçu en direct (`9b38368`)

Validations complètes sur `sprint-v5` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50513303336`](https://github.com/Joss943/linxos/actions/runs/50513303336) (16 min 45 s, vert) — inclut les mesures et captures du nouveau **Menu Démarrer Windows 11 natif C/GTK3 (`linxos-menu`, 14 Mo PSS, `670 px`, zéro coin noir)** en mode clair (`5`), sombre Dark Bloom (`5q`), recherche + lancement (`5j`), toutes les apps (`5b`) et alimentation Fluent (`5c`), ainsi que du nouveau **Spotlight macOS Tahoe natif C/GTK3 avec panneau d’aperçu en direct (`linxos-spot`, 14 Mo PSS, `700 px`, titre `Spotlight`, zéro coin noir)** sur calcul `2*(3+4) = 14` (`6b`) et conversion couleur `#38a3f0 in rgb` avec pastille live en mode sombre (`6l`).
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50513327160`](https://github.com/Joss943/linxos/actions/runs/50513327160) (22 min 23 s, vert) — **`2 059 567 104` octets** (1,918 Gio, **+0 octet** vs Vagues 3 & 4 malgré les deux nouveaux binaires C natifs, toujours `< 2 Gio` pour téléchargement direct + WebSeed `.torrent`). SHA-256 ISO `60877697b7b5d43074892038d9fa45bd181fa02e8c2ccf3812592ff5847c867e`, `.torrent` SHA-256 `33198b498a391d1e55a089ce72c4b7097c2ffd4b9b9cf218f415d7ffa89bb0af`, `btih=e44a72324fa0ccc04f685ca5a87dfdc6d6e65ea4` (983 pièces de 2 Mio).
- **Batterie QEMU complète** : [`50515887773`](https://github.com/Joss943/linxos/actions/runs/50515887773) (22 min 40 s, vert) — installation graphique **92 s**, installation chiffrée **60 s**, **record BIOS 1 Gio session ouverte à `413 Mio` (`0 Mio` swap, `picom` actif)**, session **BIOS 384 Mio ouverte à `196 Mio` (`35 Mio` swap vs `82 Mio` en bêta 1)**, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, AppArmor actif, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `50513303336`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 4 (`50500246286`) | Vague 5 (`50513303336`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 444 Kio (99,1 Mio) | **101 423 Kio (99,0 Mio)** | 194 834 Kio | **−4,6 Mio (−4,4 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | 105 925 Kio (103,4 Mio) | **107 233 Kio (104,7 Mio)** | 201 771 Kio | **−22,5 Mio (−17,7 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 124 102 Kio (121,2 Mio) | **123 728 Kio (120,8 Mio)** | 218 127 Kio | **−11,4 Mio (−8,6 %)** |
| Lite | 79 564 Kio (77,7 Mio) | 76 325 Kio (74,5 Mio) | **76 449 Kio (74,7 Mio)** | 145 270 Kio | **−3,0 Mio (−3,9 %)** |

Mesures complémentaires (`50513303336`) :
- Menu Démarrer Windows 11 natif C/GTK3 (`linxos-menu`) : **0 Kio au repos**, **14 Mo PSS** ouvert (`670 px`, zéro coin noir).
- Spotlight macOS Tahoe natif C/GTK3 avec aperçu latéral (`linxos-spot`) : **0 Kio au repos**, **14 Mo PSS** ouvert (`700 px`, zéro coin noir).
- Réglages rapides (`linxos-rapide`, `440 px`) et Centre de notifications + Calendrier (`linxos-rapide --notifications`, `404 px`) : **0 Kio au repos**, **12 Mo PSS** ouvert.
- Coins chauds Expert (`linxos-coins`, opt-in) : **343 Kio PSS** ; `linxos-clipd` (opt-in) : **336 Kio PSS** ; `linxos-notifyd` : **0 Kio repos / 3 657 Kio actif** ; `rust-glass` (Vulkan logiciel) : **136 Mo PSS** ; `greeter` : **66–67 Mo PSS**.

### Système installé dans QEMU (`50515887773`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **540** / 3 375 | 0 | 52 893 | **139 569** | **187** | 5,654 s *(4,853 s sur `50502334704`)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **633** / 3 282 | 0 | 55 081 | **232 051** | **280** | — |
| Windows BIOS 1 Gio — Connexion | **340** / 626 | 0 | 52 745 | **139 350** | **187** | 5,995 s *(5,169 s sur `50502334704`)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **413** / 553 | **0** | 54 427 | **230 890** | **278** | — |
| Windows BIOS 384 Mio — Connexion | **159** / 178 | 21 | 31 675 | **105 180** | **133** | **5,147 s** *(4,777 s sur `50502334704`)* |
| Windows BIOS 384 Mio — Session *(picom coupé)* | **196** / 141 | **35** *(−47)* | 20 146 | **114 574** | **131** | — |
| macOS chiffré 3 Gio — Connexion | **505** / 2 473 | 0 | 56 515 | **219 483** | **269** | 46,230 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **529** / 2 449 | 0 | 57 596 | **235 187** | **285** | — |

## Vague 6 — Snap Layouts visuels, Vue des tâches et Mission Control natifs C/GTK3 (`602cb6e`)

Validations complètes sur `sprint-v6` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50520076122`](https://github.com/Joss943/linxos/actions/runs/50520076122) (19 min 35 s, vert) — inclut les mesures et captures de **Snap Layouts visuels Windows 11 (`linxos-snap`, 8 Mo PSS, 6 schémas Fluent proportionnels clair `5l` & sombre `5v`, Assistant d’ancrage `5m`, zéro coin noir)**, **Vue des tâches Windows 11 (`linxos-vue --windows`, 10 Mo PSS, `5t`, zéro coin noir)**, **Mission Control macOS Tahoe (`linxos-vue --macos`, 11 Mo PSS, `6k`, barre globale `Mission Control`, zéro coin noir)** et **Centre Expert** agrandi (`880×690`, `2d`).
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50520095184`](https://github.com/Joss943/linxos/actions/runs/50520095184) (23 min 53 s, vert) — **`2 059 567 104` octets** (1,918 Gio, **+0 octet** vs Vagues 3, 4 & 5, toujours `< 2 Gio`). SHA-256 ISO `148f18b8b52f1851a09319cc746bb5816326fb56d71e5cde9f90d4da307c01c0`, `.torrent` SHA-256 `d62d4c8ab5b8a6241abb198df9b3700b8aeae3c0545481875f32d4c0b3a95945`, `btih=fcb9b160885587b4f8b5fc3fd1596722a742a989` (983 pièces de 2 Mio).
- **Batterie QEMU complète** : [`50522705243`](https://github.com/Joss943/linxos/actions/runs/50522705243) (24 min 47 s, vert) — installation graphique **106 s**, chiffrée **70 s**, UEFI 4 Gio **632 Mio / 0 swap** (`picom` actif), BIOS 1 Gio **442 Mio / 0 swap**, macOS chiffré **530 Mio / 0 swap**, restauration Btrfs réelle (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, AppArmor actif, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `50520076122`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 5 (`50513303336`) | Vague 6 (`50520076122`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 423 Kio (99,0 Mio) | **101 993 Kio (99,6 Mio)** | 194 310 Kio | **−4,0 Mio (−3,9 %)** |
| Windows 11 | 130 281 Kio (127,2 Mio) | 107 233 Kio (104,7 Mio) | **107 132 Kio (104,6 Mio)** | 200 348 Kio | **−22,6 Mio (−17,8 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 123 728 Kio (120,8 Mio) | **124 050 Kio (121,1 Mio)** | 216 830 Kio | **−11,1 Mio (−8,4 %)** |
| Lite | 79 564 Kio (77,7 Mio) | 76 449 Kio (74,7 Mio) | **76 161 Kio (74,4 Mio)** | 143 854 Kio | **−3,3 Mio (−4,3 %)** |

Mesures des 6 surfaces natives C/GTK3 à la demande (`50520076122`, **toutes à 0 Kio au repos et zéro coin noir**) :
- `linxos-snap` (Snap Layouts visuels 6 schémas + Assistant d’ancrage) : **8 Mo PSS** ouvert.
- `linxos-vue --windows` (Vue des tâches Windows 11) : **10 Mo PSS** ouvert.
- `linxos-vue --macos` (Mission Control macOS Tahoe) : **11 Mo PSS** ouvert.
- `linxos-rapide` (Réglages rapides `440 px` & Notifications + Calendrier `404 px`) : **12 Mo PSS** ouvert.
- `linxos-spot` (Spotlight macOS + aperçu latéral en direct `700 px`) : **14 Mo PSS** ouvert.
- `linxos-menu` (Menu Démarrer Windows 11 `670 px`) : **15 Mo PSS** ouvert.
- `linxos-coins` (opt-in) : **346 Kio PSS** ; `linxos-clipd` (opt-in) : **329 Kio PSS** ; `linxos-notifyd` : **0 Kio repos / 3 654 Kio actif** ; `rust-glass` (Vulkan logiciel) : **144 Mo PSS** ; `greeter` : **66–67 Mo PSS**.

### Système installé dans QEMU (`50522705243`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **539** / 3 376 | 0 | 53 482 | **139 345** | **188** | 6,192 s *(record 4,853 s sur `50502334704`)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **632** / 3 283 | 0 | 54 974 | **232 659** | **280** | — |
| Windows BIOS 1 Gio — Connexion | **335** / 631 | 0 | 52 794 | **139 807** | **188** | 6,288 s *(record 5,169 s sur `50502334704`)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **442** / 524 | **0** | 54 363 | **243 579** | **290** | — |
| Windows BIOS 384 Mio — Connexion | **160** / 177 | 21 | 29 443 | **109 044** | **135** | 6,005 s *(record 4,777 s sur `50502334704`)* |
| macOS chiffré 3 Gio — Connexion | **499** / 2 479 | 0 | 53 412 | **213 324** | **260** | 42,034 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **530** / 2 448 | 0 | 56 999 | **234 956** | **285** | — |

## Vague 7 — Launchpad / Applications & Activités (`linxos-grille`), Quick Look unifié (`linxos-look`) et passe RAM (`81c116a`)

Validations complètes sur `sprint-v7` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50536920752`](https://github.com/Joss943/linxos/actions/runs/50536920752) (16 min 25 s, vert) — vérifie visuellement **Activités Expert native (`linxos-grille --expert`, 16 Mo PSS, 3 rangées pleines sans coupure + bandeau 4 bureaux, `2-expert-activites`)**, **Launchpad / Applications macOS Tahoe natif (`linxos-grille --macos`, 14 Mo PSS, clair `6m` & sombre `6n`, barre globale `Applications`, catégories & calcul live)**, **Quick Look unifié natif sur les 4 interfaces (`linxos-look`, 13–14 Mo PSS, texte `2g` fermé par `Échap`, image `6o` fermée par `Espace`, barre globale `Aperçu rapide`)**, zéro coin noir partout, + passe RAM (seuils glibc `64/32 Kio`, détournement réversible `gphoto2.monitor` sans `gphoto2`, `malloc_trim(0)` différé dans `linxos-moniteur`).
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50536942550`](https://github.com/Joss943/linxos/actions/runs/50536942550) (22 min 40 s, vert) — **`2 059 567 104` octets** (1,918 Gio, **+0 octet** sur 5 vagues consécutives). SHA-256 ISO `0648cb456f7188e4a51f7e6e0ff988955d7dc1d65d79713e9a0a3ca570398690`, `.torrent` SHA-256 `1721aa2df196a98bfdac0e03725ec453288c96cada3794c80ed9d250fceada8b`, `btih=56d84411993099fddb1c4575fadcadebe0eb9c98` (983 pièces de 2 Mio).
- **Batterie QEMU complète** : [`50539547663`](https://github.com/Joss943/linxos/actions/runs/50539547663) (23 min 24 s, vert sur `81c116a`) et [`50536642916`](https://github.com/Joss943/linxos/actions/runs/50536642916) (22 min 18 s, vert sur `cad5536`) — **nouveau record macOS chiffré 3 Gio à `515 Mio / 0 swap` (−34 Mio vs bêta 1)**, BIOS 1 Gio stable à **433 Mio / 0 swap** (`picom` actif), UEFI 4 Gio **629–640 Mio / 0 swap** (boot **4,973 s** sur `50536642916`), BIOS 384 Mio session ouverte **193 Mio / 36 swap** (`50536642916`), restauration Btrfs (`LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_RESTAURATION_OK`), pare-feu `policy drop`, AppArmor actif, Brave Origin `159.1.101.63`.

### Sessions Xvfb au repos (hors Xvfb, `50536920752`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 6 (`50520076122`) | Vague 7 (`50536920752`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 993 Kio (99,6 Mio) | **100 634 Kio (98,3 Mio)** | 192 957 Kio | **−5,3 Mio (−5,1 %)** |
| Windows 11 *(16 proc., sans gphoto2)* | 130 281 Kio (127,2 Mio) | 107 132 Kio (104,6 Mio) | **105 912 Kio (103,4 Mio)** *(103,2 Mio sur `50534063623`)* | 199 018 Kio | **−23,8 Mio (−18,7 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 124 050 Kio (121,1 Mio) | **124 120 Kio (121,2 Mio)** *(120,3 Mio sur `50534063623`)* | 217 030 Kio | **−11,0 Mio (−8,3 %)** |
| Lite *(identité intacte)* | 79 564 Kio (77,7 Mio) | 76 161 Kio (74,4 Mio) | **75 869 Kio (74,1 Mio)** | 143 315 Kio | **−3,6 Mio (−4,6 %)** |

Mesures des **8 surfaces natives C/GTK3** à la demande (`50536920752`, **toutes à 0 Kio au repos et zéro coin noir**) :
- `linxos-snap` (Snap Layouts visuels 6 schémas + Assistant d’ancrage) : **8 Mo PSS** ouvert.
- `linxos-vue --windows` (Vue des tâches Windows 11) : **10 Mo PSS** ouvert.
- `linxos-vue --macos` (Mission Control macOS Tahoe) : **11 Mo PSS** ouvert.
- `linxos-rapide` (Réglages rapides `440 px` & Notifications + Calendrier `404 px`) : **12 Mo PSS** ouvert.
- `linxos-look` (Quick Look unifié 4 interfaces : image & texte) : **13–14 Mo PSS** ouvert.
- `linxos-spot` (Spotlight macOS + aperçu latéral en direct `700 px`) : **14 Mo PSS** ouvert.
- `linxos-grille` (Launchpad macOS `14 Mo` & Activités Expert `16 Mo`) : **14–16 Mo PSS** ouvert.
- `linxos-menu` (Menu Démarrer Windows 11 `670 px`) : **15 Mo PSS** ouvert.
- `linxos-taches` (Gestionnaire des tâches / Moniteur d’activité) : **15–16 Mo PSS** ouvert.
- `linxos-coins` (opt-in) : **341 Kio PSS** ; `linxos-clipd` (opt-in) : **346 Kio PSS** ; `linxos-notifyd` : **0 Kio repos / 3 702 Kio actif** ; `rust-glass` (Vulkan logiciel) : **148 Mo PSS** ; `greeter` : **66–67 Mo PSS**.

### Système installé dans QEMU (`50539547663` sur `81c116a` · comparé à `50536642916`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **532** / 3 383 | 0 | 52 632 | **139 021** | **187** | 6,017 s *(**4,973 s** sur `50536642916`)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **640** / 3 275 *(**629** sur `50536642916`)* | 0 | 55 191 | 243 802 *(229 214)* | 291 *(277)* | — |
| Windows BIOS 1 Gio — Connexion | **340** / 626 | 0 | 53 225 | **139 568** | **188** | 6,355 s *(**5,324 s** sur `50536642916`)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **433** / 533 | **0** | 55 022 | **230 683** | **279** | — |
| Windows BIOS 384 Mio — Connexion | **159** / 178 | 21 | 31 596 | **103 152** | **131** | 6,244 s *(**5,355 s** ; session **193 Mio / 36 swap** sur `50536642916`)* |
| macOS chiffré 3 Gio — Connexion | **495** / 2 483 | 0 | 56 012 | **216 978** | **266** | 42,194 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **515** / 2 462 *(record)* | **0** | 57 656 | **234 667** | **285** | — |

## Vague 8 — Correctifs audit complet (`AUD-01`..`AUD-12`), Palette Expert native (`linxos-pal`), `linxos-tumblerd` et rollback Btrfs LUKS2 (`21b0f1e`)

Suite à l’audit forensique complet de `0.5.0-beta.4`, les 12 points identifiés (`AUD-01` à `AUD-12` dans [BUGS.md](BUGS.md)) ont été corrigés et validés à 100 % sur `sprint-v8` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50632887445`](https://github.com/Joss943/linxos/actions/runs/50632887445) (17 min 24 s, vert) — vérifie les **9 surfaces natives C/GTK3 à 0 Kio au repos et zéro coin noir** dont la nouvelle **Palette de commandes Expert (`linxos-pal`, 12 Mo PSS ouvert, `740×548`, 7 pilules de catégories, badges raccourcis, calcul live, `2c-expert-palette.png`)**, la libération automatique de `tumblerd` au repos via l’enveloppe C **`linxos-tumblerd`** (`tumblerd libéré au repos : OK`, `Thumbnails D-Bus : OK`), et le service D-Bus autonome `org.lynxos.Notifications.service` sans `xfce4-notifyd` ni `light-locker`.
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50632868041`](https://github.com/Joss943/linxos/actions/runs/50632868041) (16 min 42 s, vert) — **`2 059 567 104` octets** (1 005 648 secteurs, **1,918 Gio**, **+0 octet** sur 6 vagues consécutives). SHA-256 ISO `b48e1329cc964979fcb16e048dc7fd5e3eac78324862329542de0a5191638a8e`, `.torrent` SHA-256 `688ce3db4e9696a1f2b9022a0c70d00d6ba69262c18d660311cd3c63e09f511a`, `btih=35c4238578ba86d5a6950cfb344b822e410f11c9` (983 pièces de 2 Mio).
- **Batterie QEMU complète + nouveau test de rollback Btrfs sur disque chiffré LUKS2 (`tests/retour-chiffre-qemu.sh`)** : [`50635143430`](https://github.com/Joss943/linxos/actions/runs/50635143430) (24 min 03 s, vert) — installation graphique **92 s**, installation chiffrée **56 s** (co-record), **nouveau record démarrage BIOS 1 Gio en `4,413 s`** (retrait de `networking.service` redondant), UEFI 4 Gio **`4,956 s`** / **`637 Mio`** / **PSS graphique record `222,4 Mio`**, macOS chiffré 3 Gio **`527 Mio`** / **PSS graphique record `228,9 Mio`**, `cryptsetup` conservé hors chiffrement (`cryptsetup-initramfs` purgé), résolution physique disque racine LUKS2 validée (`lsblk -srnpo`), et **double preuve de restauration Btrfs réelle (non chiffré + chiffré LUKS2)** avec les quatre marqueurs `LYNX_SNAPSHOT_BOOT_OK`, `LYNX_DIAGNOSTIC_OK`, `LYNX_GRUB_REFAIT_OK` (`AUD-01` via `systemd-run`) et `LYNX_RESTAURATION_OK`.

### Sessions Xvfb au repos (hors Xvfb, `50632887445`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 7 (`50536920752`) | Vague 8 (`50632887445`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 100 634 Kio (98,3 Mio) | **101 427 Kio (99,0 Mio)** | 192 903 Kio | **−4,6 Mio (−4,4 %)** |
| Windows 11 *(15 proc., `linxos-tumblerd`)* | 130 281 Kio (127,2 Mio) | 105 912 Kio (103,4 Mio) | **102 715 Kio (100,3 Mio)** *(record)* | 194 928 Kio | **−26,9 Mio (−21,1 %)** |
| macOS Tahoe | 135 393 Kio (132,2 Mio) | 124 120 Kio (121,2 Mio) | **122 961 Kio (120,1 Mio)** *(record)* | 215 023 Kio | **−12,1 Mio (−9,2 %)** |
| Lite *(identité intacte)* | 79 564 Kio (77,7 Mio) | 75 869 Kio (74,1 Mio) | **75 820 Kio (74,0 Mio)** *(record)* | 144 503 Kio | **−3,7 Mio (−4,8 %)** |

Mesures des **9 surfaces natives C/GTK3** à la demande (`50632887445`, **toutes à 0 Kio au repos et zéro coin noir**) :
- `linxos-snap` (Snap Layouts visuels 6 schémas + Assistant d’ancrage) : **8 Mo PSS** ouvert.
- `linxos-vue --windows` (Vue des tâches Windows 11) : **10 Mo PSS** ouvert.
- `linxos-vue --macos` (Mission Control macOS Tahoe) : **11 Mo PSS** ouvert.
- `linxos-pal` (**Palette de commandes Expert `740×548`, nouveau Vague 8**) : **12 Mo PSS** ouvert.
- `linxos-rapide` (Réglages rapides `440 px` & Notifications + Calendrier `404 px`) : **12 Mo PSS** ouvert.
- `linxos-look` (Quick Look unifié 4 interfaces : image & texte) : **13–14 Mo PSS** ouvert.
- `linxos-spot` (Spotlight macOS + aperçu latéral en direct `700 px`) : **14 Mo PSS** ouvert.
- `linxos-grille` (Launchpad macOS `14 Mo` & Activités Expert `15 Mo`) : **14–15 Mo PSS** ouvert.
- `linxos-menu` (Menu Démarrer Windows 11 `670 px`) : **15 Mo PSS** ouvert.
- `linxos-taches` (Gestionnaire des tâches / Moniteur d’activité) : **15–16 Mo PSS** ouvert.
- `linxos-coins` (opt-in) : **336 Kio PSS** ; `linxos-clipd` (opt-in) : **338 Kio PSS** ; `linxos-notifyd` : **0 Kio repos / 3 713 Kio actif** ; `rust-glass` (Vulkan logiciel) : **142 Mo PSS** ; `greeter` : **66–67 Mo PSS**.

### Système installé dans QEMU (`50635143430` sur ISO `50632868041`, commit `21b0f1e`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **549** / 3 364 | 0 | 52 758 | **139 317** | **187** | **4,956 s** *(2,205 s noyau + 2,751 s userspace)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **637** / 3 276 *(619 sur `50628397814`)* | **0** | 54 512 | **227 758** *(record, 222,4 Mio)* | **275** *(record)* | — |
| Windows BIOS 1 Gio — Connexion | **341** / 623 | 0 | 53 320 | **139 644** | **188** | **4,413 s** *(record absolu, 2,348 s userspace)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **429** / 535 | **0** | 55 066 | **228 242** *(222,9 Mio)* | **276** | — |
| Windows BIOS 384 Mio — Connexion | **161** / 174 | 18 | 20 289 | **130 298** | **147** | **4,864 s** *(session `210 Mio / 49 swap` sur `50628397814`)* |
| macOS chiffré 3 Gio — Connexion | **456** / 2 520 | 0 | 53 635 | **193 892** | **241** | 42,668 s *(userspace **2,922 s**, saisie incluse)* |
| macOS chiffré 3 Gio — Session | **527** / 2 448 | **0** | 57 129 | **234 382** *(record, 228,9 Mio)* | **284** | — |

## Vague 9 — Presse-papiers & Émojis unifiés (`linxos-clip`), menu Logo macOS clair givré, icônes symboliques et Windows 11 < 100 Mio (`a8df4ed`)

Validations complètes sur `sprint-v9` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50652552145`](https://github.com/Joss943/linxos/actions/runs/50652552145) (16 min 45 s, vert) — **10 surfaces natives C/GTK3 à 0 Kio au repos et zéro coin noir**, complétées par **`linxos-clip` (`Win+V` Presse-papiers 9 Mo PSS & `Win+.` Émojis/Symboles 432 px 13 Mo PSS, captures `5w`, `5x`, `6p`)**, **menu Logo macOS clair givré (`6c-macos-menu-logo.png`, `dark-mode=false` en mode clair, −2,7 Mio PSS sur macOS Tahoe)**, **3 icônes symboliques natives 16×16** (`linxos-controle-symbolic`, `linxos-rapide-symbolic`, `linxos-notifs-symbolic`), pré-rendu PNG 24/48 px du logo Démarrer, `color-scheme='classic'` précompilé dans `00-linxos` + garde `mousepad_theme()`, et finition `Centre Expert` (`900×720`, zéro troncature). **Windows 11 franchit la barre des `< 100 Mio` au repos (`99,8 Mio`, −21,5 % vs bêta 1) et macOS Tahoe chute à `117,5 Mio` (−11,1 %).**
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50652575045`](https://github.com/Joss943/linxos/actions/runs/50652575045) (23 min 16 s, vert) — **`2 059 567 104` octets** (1 005 648 secteurs, **1,918 Gio**, **+0 octet** sur 7 vagues consécutives). SHA-256 ISO `aac331403e1ea748c16650d2db0f64a1ba23f1e4bc4f8f2262eeb2f866339261`, `.torrent` SHA-256 `d4d9476f4fb1a62b642437e1f64571a135201c820826477e3053a351d90ad8f7`, `btih=6db709f8a4cbe0cf5448b7aa3a824a371dc84cd5` (983 pièces de 2 Mio).
- **Batterie QEMU complète + double rollback Btrfs (clair & chiffré LUKS2)** : [`50655215275`](https://github.com/Joss943/linxos/actions/runs/50655215275) (26 min 47 s, vert, **zéro avertissement même à 384 Mio**) — installation graphique **92 s**, chiffrée **59 s**, **nouveaux records absolus de PSS graphique** sur Windows UEFI 4 Gio (**`222,3 Mio`** / `275 Mo` prog.), Windows BIOS 1 Gio (**`413 Mio / 0 swap`**, **`222,3 Mio`** PSS / `275 Mo` prog.), Windows BIOS 384 Mio (**`154 Mio`** connexion / **`95,3 Mio`** PSS / **`128 Mo`** prog. et session ouverte **`203 Mio / 31 swap`** record), et **macOS chiffré LUKS2 3 Gio (`525 Mio / 0 swap`, PSS graphique record `225,9 Mio` −3,0 Mio vs V8 / `282 Mo` prog.)**, double rollback Btrfs (clair + LUKS2) + `LYNX_GRUB_REFAIT_OK` + `diagnostic.sh` 100 % verts.

### Sessions Xvfb au repos (hors Xvfb, `50652552145`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 8 (`50632887445`) | Vague 9 (`50652552145`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 427 Kio (99,0 Mio) | **101 637 Kio (99,3 Mio)** *(98,5 sur `50646907369`)* | 193 819 Kio | **−4,3 Mio (−4,2 %)** |
| Windows 11 *(15 proc., `linxos-tumblerd`)* | 130 281 Kio (127,2 Mio) | 102 715 Kio (100,3 Mio) | **102 214 Kio (99,8 Mio)** *(record, < 100 Mio)* | 195 140 Kio | **−27,4 Mio (−21,5 %)** |
| macOS Tahoe *(`dark-mode=false` clair)* | 135 393 Kio (132,2 Mio) | 122 961 Kio (120,1 Mio) | **120 359 Kio (117,5 Mio)** *(record, 117,4 sur `50644503199`)* | 213 124 Kio | **−14,7 Mio (−11,1 %)** |
| Lite *(identité intacte)* | 79 564 Kio (77,7 Mio) | 75 820 Kio (74,0 Mio) | **75 843 Kio (74,1 Mio)** *(73,7 sur `50646907369`)* | 144 185 Kio | **−3,6 Mio (−4,6 %)** |

Mesures des **10 surfaces natives C/GTK3** à la demande (`50652552145`, **toutes à 0 Kio au repos et zéro coin noir**) :
- `linxos-snap` (Snap Layouts visuels 6 schémas + Assistant d’ancrage) : **8 Mo PSS** ouvert.
- `linxos-clip` (**Presse-papiers & Émojis unifiés `432 px`, nouveau Vague 9**) : **9 Mo PSS** (Presse-papiers) / **13 Mo PSS** (Émojis & Symboles).
- `linxos-vue --windows` (Vue des tâches Windows 11) : **10 Mo PSS** ouvert.
- `linxos-vue --macos` (Mission Control macOS Tahoe) : **11 Mo PSS** ouvert.
- `linxos-pal` (Palette de commandes Expert `740×548`) : **12 Mo PSS** ouvert.
- `linxos-rapide` (Réglages rapides `440 px` & Notifications + Calendrier `404 px`) : **12 Mo PSS** ouvert.
- `linxos-look` (Quick Look unifié 4 interfaces : image & texte) : **13–14 Mo PSS** ouvert.
- `linxos-spot` (Spotlight macOS + aperçu latéral en direct `700 px`) : **14 Mo PSS** ouvert.
- `linxos-grille` (Launchpad macOS & Activités Expert) : **15 Mo PSS** ouvert.
- `linxos-menu` (Menu Démarrer Windows 11 `670 px`) : **15 Mo PSS** ouvert.
- `linxos-taches` (Gestionnaire des tâches / Moniteur d’activité) : **15–16 Mo PSS** ouvert.
- `linxos-coins` (opt-in) : **351 Kio PSS** ; `linxos-clipd` (opt-in) : **340 Kio PSS** ; `linxos-notifyd` : **0 Kio repos / 3 756 Kio actif** ; `rust-glass` (Vulkan logiciel) : **147 Mo PSS** ; `greeter` : **66–67 Mo PSS**.

### Système installé dans QEMU (`50655215275` sur ISO `50652575045`, commit `a8df4ed`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Total programmes (Mio) | Démarrage |
|---|---:|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **547** / 3 367 | 0 | 52 978 | **139 352** | **187** | 5,396 s *(record 4,853 s V4 / 4,956 s V8)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **637** / 3 278 | **0** | 54 762 | **227 598** *(record, 222,3 Mio)* | **275** *(co-record)* | — |
| Windows BIOS 1 Gio — Connexion | **337** / 629 | 0 | 52 745 | **139 389** | **187** | 5,473 s *(record 4,413 s V8)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **413** / 553 *(co-record)* | **0** | 54 488 | **227 605** *(record, 222,3 Mio)* | **275** *(record)* | — |
| Windows BIOS 384 Mio — Connexion | **154** / 183 *(record)* | 20 | 33 545 | **97 597** *(record, 95,3 Mio)* | **128** *(record)* | 5,537 s *(record 4,777 s V4)* |
| Windows BIOS 384 Mio — Session *(ouverte OK)* | **203** / 133 | **31** *(record bas swap)* | 17 142 | **131 949** | **145** | — |
| macOS chiffré 3 Gio — Connexion | **494** / 2 483 | 0 | 55 835 | **226 142** | **275** | 46,935 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **525** / 2 453 | **0** | 57 613 | **231 299** *(record, 225,9 Mio)* | **282** *(record)* | — |

## Vague 10 — `Win+X` & `Ctrl+Alt+Suppr` natifs (`linxos-winx`), *À propos* natif (`linxos-apropos`) et Notifications unifiées (`92024e2`)

Validations complètes sur `sprint-v10` (fusionnée dans `review`) :
- **Aperçu Xvfb des quatre profils** : [`50663224240`](https://github.com/Joss943/linxos/actions/runs/50663224240) (17 min 45 s, vert) — **12 surfaces natives C/GTK3 à 0 Kio au repos et zéro coin noir**, complétées par **`linxos-winx`** (**Menu rapide `Win+X` `356 px` à 13 Mo PSS** & **Écran sécurité plein écran `Ctrl+Alt+Suppr` à 13 Mo PSS**, captures `5e`, `5g`), **`linxos-apropos`** (*À propos de Lynx OS* `412 px` façon *À propos de ce Mac* à **12 Mo PSS**, capture `6q`, barre globale `À propos`) et le **Centre de notifications + Calendrier unifié sur macOS Tahoe (`linxos-rapide --notifications` haut-droite, 12 Mo PSS, capture `6r`, barre globale `Notifications`)** et Expert.
- **Construction ISO `zstd` niveau 19 + `.torrent`** : [`50663229422`](https://github.com/Joss943/linxos/actions/runs/50663229422) (22 min 01 s, vert) — **`2 059 567 104` octets** (1 005 648 secteurs, **1,918 Gio**, **+0 octet** sur 8 vagues consécutives). SHA-256 ISO `7385c80125dcab44458675e0f4cc317e35eb8b8278099837341aabcfb882fcb0`, `.torrent` SHA-256 `fe138c1d9c5e212b5774cb4f3a4424cec6712fc6a3156550a043fabf66ec9a7c`, `btih=c16cda229d8bd199af885737fc1b94766d0a0824` (983 pièces de 2 Mio).
- **Batterie QEMU complète + double rollback Btrfs (clair & chiffré LUKS2)** : [`50665907541`](https://github.com/Joss943/linxos/actions/runs/50665907541) (25 min 36 s, vert, meilleur temps de suite) — **nouveau record d’installation graphique (`89 s`, −26,4 % vs bêta 1)**, chiffrée **69 s**, **nouveau record mémoire Windows UEFI 4 Gio (`626 Mio / 0 swap`, −53 Mio vs bêta 1, PSS graphique `222,5 Mio`)**, Windows BIOS 1 Gio **`413 Mio / 0 swap`**, Windows BIOS 384 Mio **`157 Mio` connexion / `206 Mio` session**, **macOS chiffré LUKS2 3 Gio (`525 Mio / 0 swap`, nouveau record PSS graphique `225,7 Mio`)**, double rollback Btrfs (clair + LUKS2) + `LYNX_GRUB_REFAIT_OK` + `diagnostic.sh` (incluant les 7 nouveaux contrôles Vague 10) 100 % verts.

### Sessions Xvfb au repos (hors Xvfb, `50663224240`)

| Interface | 0.5.0-beta.1 (`49423962575`) | Vague 9 (`50652552145`) | Vague 10 (`50663224240`) | Avec Xvfb | Écart vs bêta 1 |
|---|---:|---:|---:|---:|---:|
| Expert | 106 076 Kio (103,6 Mio) | 101 637 Kio (99,3 Mio) | **101 426 Kio (99,0 Mio)** | 192 819 Kio | **−4,6 Mio (−4,4 %)** |
| Windows 11 *(15 proc., `linxos-tumblerd`)* | 130 281 Kio (127,2 Mio) | **102 214 Kio (99,8 Mio)** | **103 073 Kio (100,7 Mio)** *(99,6 sur `50660333016`)* | 195 204 Kio | **−26,5 à −27,6 Mio (−21 %)** |
| macOS Tahoe *(`dark-mode=false` clair)* | 135 393 Kio (132,2 Mio) | **120 359 Kio (117,5 Mio)** | **121 284 Kio (118,4 Mio)** *(117,7 sur `50660333016`)* | 213 321 Kio | **−13,8 à −14,7 Mio (−11 %)** |
| Lite *(identité intacte)* | 79 564 Kio (77,7 Mio) | 75 843 Kio (74,1 Mio) | **76 012 Kio (74,2 Mio)** *(73,8 sur `50660333016`)* | 143 863 Kio | **−3,5 Mio (−4,5 %)** |

Mesures des **12 surfaces natives C/GTK3** à la demande (`50663224240`, **toutes à 0 Kio au repos et zéro coin noir**) :
- `linxos-snap` (Snap Layouts visuels 6 schémas + Assistant d’ancrage) : **8 Mo PSS**.
- `linxos-clip` (Presse-papiers & Émojis unifiés `432 px`) : **8 Mo PSS** (Presse-papiers) / **13 Mo PSS** (Émojis).
- `linxos-vue` (Vue des tâches Windows 11 / Mission Control macOS) : **10–12 Mo PSS**.
- `linxos-pal` (Palette de commandes Expert `740×548`) : **12 Mo PSS**.
- `linxos-rapide` (Réglages rapides `440 px` & Notifications + Calendrier **Windows + macOS + Expert**) : **12 Mo PSS**.
- `linxos-apropos` (**À propos de Lynx OS `412 px`, nouveau Vague 10**) : **12 Mo PSS**.
- `linxos-winx` (**Menu rapide `Win+X` `356 px` & Écran sécurité `Ctrl+Alt+Suppr`, nouveau Vague 10**) : **13 Mo PSS**.
- `linxos-look` (Quick Look unifié 4 interfaces) : **13–14 Mo PSS**.
- `linxos-spot` (Spotlight macOS + aperçu latéral en direct `700 px`) : **14 Mo PSS**.
- `linxos-menu` (Menu Démarrer Windows 11 `670 px`) : **14 Mo PSS**.
- `linxos-grille` (Launchpad macOS & Activités Expert) : **14–16 Mo PSS**.
- `linxos-taches` (Gestionnaire des tâches / Moniteur d’activité) : **15 Mo PSS**.

### Système installé dans QEMU (`50665907541` sur ISO `50663229422`, commit `92024e2`)

| VM et état | RAM utilisée / disponible (Mio) | Échange (Mio) | PSS socle (Kio) | PSS graphique (Kio) | Démarrage |
|---|---:|---:|---:|---:|---:|
| Windows UEFI 4 Gio — Connexion | **533** / 3 381 | 0 | 52 653 | **139 261** | 6,098 s *(record 4,853 s V4 / 4,956 s V8)* |
| Windows UEFI 4 Gio — Session *(picom actif)* | **626** / 3 289 *(record)* | **0** | 54 430 | **227 824** *(222,5 Mio)* | — |
| Windows BIOS 1 Gio — Connexion | **335** / 632 | 0 | 52 528 | **139 480** | 6,585 s *(record 4,413 s V8)* |
| Windows BIOS 1 Gio — Session *(picom actif)* | **413** / 554 *(co-record)* | **0** | 55 057 | **227 746** *(222,4 Mio)* | — |
| Windows BIOS 384 Mio — Connexion | **157** / 180 | 21 | 31 721 | **105 217** | 6,336 s *(record 4,777 s V4)* |
| Windows BIOS 384 Mio — Session *(ouverte OK)* | **206** / 130 | 50 | 18 716 | **126 086** | — |
| macOS chiffré 3 Gio — Connexion | **473** / 2 504 | 0 | 53 707 | **185 973** | 41,640 s *(saisie incluse)* |
| macOS chiffré 3 Gio — Session | **525** / 2 452 | **0** | 57 167 | **231 150** *(record, 225,7 Mio)* | — |


