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
