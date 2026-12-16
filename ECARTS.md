# Écarts visuels — Windows 11 et macOS Tahoe

Les captures de ce dépôt documentent Lynx. Aucun Windows 11 ni macOS Tahoe n’est installé dans l’environnement de validation ; le tableau décrit donc les écarts connus à partir des spécifications officielles et des captures Lynx existantes. Il ne prouve pas une comparaison au pixel près.

## Comparaison des écrans

Les références ouvrent les publications des éditeurs. Les miniatures sont les captures de Lynx sur écran virtuel 1920 × 1080. Les dimensions et l’échelle des visuels de référence varient.

| Référence publique | Capture Lynx | Différence observable |
|---|---|---|
| [Microsoft, menu Démarrer](https://support.microsoft.com/en-gb/windows/experience/personalization/customize-the-windows-start-menu) | [![Menu Démarrer](web/img/5-windows-demarrer.png)](web/img/5-windows-demarrer.png) | La recherche et les épingles sont présentes. Le menu de Lynx privilégie les outils installés et ne propose pas de recommandations distantes. |
| [Microsoft, barre des tâches](https://support.microsoft.com/en-us/windows/experience/personalization/customize-the-taskbar-in-windows) | [![Réglages rapides](web/img/5d-windows-reglages-rapides.png)](web/img/5d-windows-reglages-rapides.png) | La grille Lynx conserve deux colonnes. Les curseurs natifs sont absents. |
| [Apple, centre de contrôle Tahoe](https://www.apple.com/newsroom/images/2025/06/macos-tahoe-26-makes-the-mac-more-capable-productive-and-intelligent-than-ever/article/Apple-WWDC25-macOS-Tahoe-26-Control-Center-250609_big.jpg.large.jpg) | [![Centre de contrôle](web/img/6i-macos-verre.png)](web/img/6i-macos-verre.png) | Le matériau ne réfracte que le fond interne du panneau. La disposition des commandes est propre à Lynx. |
| [Apple, Spotlight](https://www.apple.com/newsroom/2025/06/macos-tahoe-26-makes-the-mac-more-capable-productive-and-intelligent-than-ever/) | [![Calcul dans Spotlight](web/img/6b-macos-spotlight.png)](web/img/6b-macos-spotlight.png) | Le calcul est local et le résultat est copié après validation. Les actions interapplications et les aperçus ne sont pas reproduits. |

## Windows 11

| Élément | Référence réelle | Lynx avant sprint | Rapprochement | État / preuve |
|---|---|---|---|---|
| Réglages rapides | Panneau de commandes accessibles depuis la barre; raccourci Win+A. [Microsoft](https://support.microsoft.com/en-us/accessibility/windows/navigate-and-explore-the-windows-taskbar). | Liste verticale d’une colonne, 12 lignes. | Grille 2 colonnes × 6 tuiles (440 px), thèmes clair et sombre synchronisés, raccourcis clavier `Alt+↑`/`↓` volume et profil d’alimentation. | Vérifié clair et sombre (`5d`, `5r`) dans [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940). Curseurs graphiques natifs absents sous Rofi. |
| Centre de notifications | Panneau notifications + Ne pas déranger (`Win+N`). | Absent (démon `xfce4-notifyd` permanent ~16 Mo). | `linxos-notifyd` (C/Cairo, 0 Mo au repos) + panneau `Win+N` (`linxos-notifications`) avec historique, Ne pas déranger et effacement. | Vérifié (`5s-windows-notifications.png`, 0 Kio repos / 3,6 Mio actif) dans [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940). |
| Mode sombre cohérent | Barre des tâches, menus, fenêtres et éditeurs sombres. | Barre des tâches Windows et Mousepad restaient clairs en mode sombre. | Synchronisation complète barre `xfce4-panel`, menu Démarrer, réglages rapides, notifications, Thunar, Mousepad (`cobalt`) et icônes `We10X-dark`. | Vérifié (`5p`, `5q`, `5r`) dans [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940). |
| Snap Layouts | Win+Z ou survol du bouton maximiser; Snap Assist et groupes. [Microsoft Snap](https://support.microsoft.com/en-us/windows/experience/snap-your-windows) | Win+Z ouvre un assistant séparé et Win+flèches ancre; pas de flyout au survol du bouton. | Pas de modification dans ce sprint; évaluer hook de survol XFWM et grille testable. | Écart connu, non livré. Captures Lynx existantes : les fichiers `5l-windows-dispositions.png` et `5m-windows-assistant-ancrage.png` dans l’artefact d’aperçu. |
| Menu Démarrer | Disposition Windows avec recherche et sections configurables. | Grille d’apps et recherche Rust; sections/rendu ne sont pas identiques. | Maintenir recherche locale et menu sans recommandations publicitaires; refonte exacte à comparer à une capture native. | Écart partiel; capture Lynx `5-windows-demarrer.png` dans l’artefact d’aperçu. |
| Mica, transitions, icônes et sons | Fluent Design; effets sensibles au contexte et aux performances. | Thème et picom, mais pas tous les matériaux, animations, glyphes ou sons du système Windows. | Repli performances existant; n’ajouter du flou/matériau qu’avec mesure et comparaison côte à côte. | Non prouvé au pixel; à faire. |
| Widget moniteur | Pas de carte système semblable dans l’interface Windows standard. | Moniteur Lynx visible en haut à droite dans les captures. | Masquer automatiquement sur Windows; un réglage manuel peut le réactiver. | Masquage, réactivation et retour au choix automatique vérifiés sous Xvfb. |

## macOS Tahoe 26

| Élément | Référence réelle | Lynx avant sprint | Rapprochement | État / preuve |
|---|---|---|---|---|
| Spotlight | Spotlight Tahoe ajoute résultats d’apps, fichiers, actions et presse-papiers. [Nouveautés Apple](https://support.apple.com/en-by/122868), [HIG macOS](https://developer.apple.com/design/human-interface-guidelines/designing-for-macos). | Rofi `drun` pour applications; pas de calcul inline ni d’historique/aperçu natif. | Calculatrice scientifique + conversions unités/bases (Rust), recherche de fichiers (`f`), commandes (`>`), snippets (`s`), emojis (`e`), routines (`a`) et presse-papiers (`cb`), 100 % hors ligne. | Calcul (`14`), recherche fichiers, snippets et emojis validés dans [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940). Aperçu latéral riche et résultats groupés dans une vue unique restent des écarts. |
| Apparence verre / Liquid Glass | Tahoe adopte des contrôles et surfaces translucides. [Apple](https://support.apple.com/en-gb/guide/mac-help/apd07d671600/26/mac/26). | Thème MacTahoe et effets picom; ce n’est pas le rendu Liquid Glass natif. | Panneau `rust-glass` 0.4.0 en modes clair ET sombre (`6i`, `6j`), états actifs mis en avant, curseurs temps réel volume + luminosité, repli Rofi auto. | Vérifié clair et sombre (`6i`, `6j`) dans [`49659182940`](https://github.com/Joss943/linxos/actions/runs/49659182940). La réfraction en direct du bureau entier reste absente sous X11. |
| Dock | Dock Tahoe : séparation, indicateurs, masquage et option d’agrandissement. [Apple Dock](https://support.apple.com/en-za/guide/mac-help/-mchlp1119/mac). | Docklike intégré au panneau (clair même en mode sombre) ; pas d’agrandissement d’icônes. | Dock sombre synchronisé en mode sombre (`panel-3/background-rgba`), léger sans Plank. | Dock sombre vérifié (`6g`, `6j`). L’agrandissement dynamique au survol reste un écart connu non livré. |
| Launchpad / Apps | Tahoe remplace Launchpad par une expérience Apps. [Apple Tahoe](https://support.apple.com/en-gb/guide/mac-help/apd07d671600/26/mac/26); [historique de la transition](https://www.macrumors.com/2025/06/09/MACOS-TAHOE-LAUNCHPAD-APP-LIBRARY/). | Grille d’activités Rofi façon Launchpad. | Garder la grille Lynx comme fonction personnalisable sans la présenter comme une copie de Tahoe. | Écart documenté; décision notée dans `DECISIONS.md`. |
| Barre de menus | Barre globale et extras de menus. [HIG barre de menus](https://developer.apple.com/design/human-interface-guidelines/the-menu-bar). | Barre XFCE globale et menu d’application; icônes et ordre des extras ne sont pas identiques. | Vérifier ordre, rendu et détails avec capture de référence native. | Écart partiel (`6-macos.png`). Hors fenêtre ouverte, `vala-panel-appmenu` affiche `Xfdesktop` (BUG-11 documenté). |
| Moniteur système | Aucun overlay permanent à cet emplacement dans l’interface standard. | Widget Lynx visible en haut à droite. | Masquer par défaut sur macOS; activation manuelle persistante. | Le processus est absent au repos en mode automatique. |

## Protocole avant de fermer un écart

1. Capturer l’OS réel et Lynx à même résolution, échelle, thème clair/sombre et état de fenêtre.
2. Vérifier les marges, tailles, ordre, survol, clavier et transitions dans une vidéo courte.
3. Noter les changements fonctionnels distincts des détails que le gestionnaire de fenêtres ne peut pas reproduire.
4. Mesurer la mémoire au repos et le coût pendant l’effet; conserver le repli automatique sur machine lente.
