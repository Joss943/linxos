# Roadmap — idées et priorité

Échelle : douleur et valeur 1 (faible) à 5 (forte). Complexité : S/M/L. Impact RAM/disk : estimation de conception seulement, la taille et la RAM doivent être mesurées avant livraison.

| Priorité | Idée | Origine / douleur observée | Douleur × valeur | Complexité | Impact RAM/disque | Verdict |
|---|---|---|---:|---|---|---|
| P0 | Calculs dans Spotlight et palette Expert | Les lanceurs Raycast incluent calculs et actions; voir [Raycast Quickstart](https://manual.raycast.com/quickstart). Besoin d’un calcul ponctuel sans ouvrir une application. | 4 × 5 | M | quelques Ko au repos (mode à la demande), binaire Rust minime + xclip | Livré dans le code; tests CI/QEMU à finir. |
| P0 | Tuiles de réglages 2 × 6 | Les panneaux natifs Windows/macOS regroupent des commandes fréquentes. [Microsoft Quick Settings](https://support.microsoft.com/en-us/accessibility/windows/navigate-and-explore-the-windows-taskbar) | 4 × 4 | S | aucune mémoire permanente; aucun paquet | Livré dans le code; captures et contrôle de géométrie CI à finir. |
| P0 | Moniteur auto selon le profil | Un widget de métriques fixe est visible sur les captures Win/macOS et coûte 4 Mo PSS dans la mesure Xvfb actuelle. | 3 × 4 | S | environ −4 Mo PSS Win/macOS à confirmer; 0 octet paquet | Livré dans le code; mesure comparative CI à finir. |
| P1 | Historique et recherche de fichiers dans les lanceurs | Spotlight/Raycast mettent en avant fichiers et récents; l’implémentation actuelle lance surtout des applications. | 4 × 5 | L | index persistant potentiellement coûteux | Reporter : définir indexation opt-in, confidentialité et RAM avant d’implémenter. |
| P1 | Snap flyout sur bouton Agrandir | Windows 11 présente ses dispositions au survol du bouton maximiser et Win+Z. [Microsoft Snap](https://support.microsoft.com/en-us/windows/experience/snap-your-windows) | 4 × 5 | L | pas de service attendu | Reporter : le gestionnaire XFWM ne fournit pas les événements Win32 équivalents ; prototype à mesurer avec X11/Wayland avant livraison. |
| P1 | Dock macOS magnifiable | Le Dock de macOS permet agrandissement; [réglages du Dock Apple](https://support.apple.com/en-za/guide/mac-help/-mchlp1119/mac). | 3 × 4 | M | la configuration actuelle choisit Docklike pour éviter Plank (coût historique ≈28 Mo dans le commentaire du dépôt) | Reporter jusqu’à mesure du coût et test sur machine basse performance. |
| P1 | Centre de contrôle volume/luminosité en curseurs | Les réglages rapides actuels activent/désactivent le son mais n’ont pas de curseur de volume ou de luminosité | 4 × 4 | M | faible au repos | Reporter : luminosité dépend du matériel; ajouter détection/retour d’erreur avant action. |
| P1 | Snap groups / dispositions par espace | Windows et PowerToys conservent et relancent des groupes; [PowerToys Workspaces](https://learn.microsoft.com/en-gb/windows/powertoys/workspaces). | 4 × 4 | L | config utilisateur, aucun daemon | Reporter : modèle d’état et restauration à spécifier. |
| P2 | Mission Control façon Tahoe | Fonction native pour visualiser bureaux et fenêtres. | 3 × 4 | L | mémoire à mesurer | Reporter : capture et comportement natifs requis. |
| P2 | « Launchpad » paginé exact Tahoe | En contradiction avec la suppression de Launchpad en macOS 26 et l’arrivée de Apps. [Apple macOS Tahoe](https://support.apple.com/en-gb/guide/mac-help/apd07d671600/26/mac/26), [contexte sur Launchpad](https://www.macrumors.com/2025/06/09/MACOS-TAHOE-LAUNCHPAD-APP-LIBRARY/). | 2 × 3 | M | mémoire à mesurer | Ne pas appeler cela une fonction fidèle à Tahoe; éventuelle grille Lynx reste personnalisable. |

## Hors roadmap immédiate

- Les fonctionnalités « snippets », actions contextuelles et historique de commandes de Raycast demandent un modèle de confidentialité, effacement et permissions avant implémentation.
- Nouveaux sons/cursors, animations, raccourcis et fonds ne seront pas ajoutés sans capture de référence sous Windows 11/macOS Tahoe et validation du coût.
