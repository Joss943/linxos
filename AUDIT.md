# Audit des sessions, coûts et mesures

## Avant sprint — CI de référence

Les fichiers de référence proviennent de l’artefact GitHub Actions `apercu-linxos` du run `49141335557` (`test/v0.4`, pas `main`). L’aperçu exécute une session X11 sous Xvfb et somme les PSS des processus de l’utilisateur.

| Interface | PSS publié par l’ancien workflow (Mo) | Xvfb compris dans le total (Mo) | PSS hors Xvfb recalculé (Mo) | Moniteur inclus? | Interprétation |
|---|---:|---:|---:|---|---|
| Expert | 199 | 100 | 99 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique. |
| Windows 11 | 240 | 104 | 136 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique. |
| macOS Tahoe | 237 | 108 | 129 | Oui, 4 Mo PSS | Mesure d’aperçu synthétique; un wrapper de menu global ajoute 15 Mo PSS. |
| Lite | 176 | 102 | 74 | Oui, 8 Mo PSS dans cet artefact | Mesure non modifiée, gardée comme garde-fou de démarrage. |

La valeur « hors Xvfb » correspond à une somme des PSS processus et non à la mémoire physique totale consommée par un PC. Elle ne s’aligne pas sur les chiffres `free -m` du test QEMU ni sur les anciennes valeurs arrondies du README (70/220/290/345 Mo). Les chiffres du README seront revus après la nouvelle exécution avec les deux totaux, et ne seront pas remplacés par une mesure incompatible.

## QEMU de référence

Run test ISO/QEMU `49139510310`, `test/v0.4` :

| Configuration | `free -m` used / available | Somme PSS des processus | Observation |
|---|---:|---:|---|
| BIOS, VM 384 Mo, Windows, session ouverte | 214 / 121 Mo | 144 Mo | 90 Mo de swap actif. Forte pression mémoire, pas directement comparable à la machine réelle. |
| UEFI, VM 4 Go, session Windows | 666 / 3 247 Mo | 318 Mo | Pas de swap; `systemd-analyze` annonce 5,050 s dans le journal docteur. |
| UEFI, installation chiffrée, VM 3 Go, session macOS | 572 / 2 403 Mo | 325 Mo | Aucun swap; 43,803 s inclut le démarrage chiffré et n’est pas comparable au temps Windows. |

Les processus Xorg, le cache noyau, l’hyperviseur et l’écran greeter changent le total. Le workflow aperçu ne représente pas ce QEMU.

## Changements et coûts attendus

| Changement | Résident au repos | Taille disque/ISO | Mesure requise après build |
|---|---|---|---|
| `linxos-calcul-mode` Rust + xclip | Calculateur à la demande, aucun démon; binaire hors mode inactif | Dépendance xclip ajoutée à `linxos-desktop`; à relever avec `Installed-Size` et taille finale ISO. | PSS individuel du mode pendant affichage, taille du paquet, calcul/copie dans Rofi. |
| Grille réglages 2 × 6 | Aucun processus nouveau | CSS Rofi seulement | Capture et dimensions sur 1920×1080; pas de hausse du PSS au repos attendue. |
| Moniteur `auto` par interface | Windows/macOS : cible −4 Mo PSS; Expert : sans changement | Pas de binaire retiré | Rapport PSS par interface et capture; confirmer qu’un réglage manuel `on` persiste après changement de profil. |

## Statut de la mesure de sprint

En attente de l’aperçu et du test QEMU exécutés sur `sprint-interfaces`. Ajouter ici leurs IDs, SHA exact, sommes PSS hors/avec Xvfb, mesures pendant calcul et captures. Aucune cible de RAM n’est déclarée atteinte avant ces résultats.
