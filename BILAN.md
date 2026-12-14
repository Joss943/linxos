# Bilan de la version de développement de Lynx OS

La branche `review` réunit `sprint-24h`, `sprint-interfaces` et `sprint-systeme`. Elle ne modifie ni `main` ni la dernière version stable. Le [journal](JOURNAL.md) retrace les travaux réellement effectués. Les trois missions de 24 h ne constituent pas trois campagnes de 24 h intégralement exécutées.

**Point important pour les anciennes installations.** La trace de l’ancien installateur pouvait enregistrer le mot de passe du compte et la phrase LUKS. Ne pas partager le journal. Lire les [précautions](docs/journal-installation.md). La correction couvre les nouvelles installations.

## Image et essais système

L’[ISO du commit 5cdff20](https://github.com/Joss943/linxos/actions/runs/49351614955) a été [retestée dans QEMU](https://github.com/Joss943/linxos/actions/runs/49406426186). Le premier contrôle du disque cherchait la cible d’un lien absolu Brave sur le système hôte. Le test corrigé suit ce lien dans la racine installée. Le dernier changement de thèmes concerne les paquets de bureau. La [nouvelle image](https://github.com/Joss943/linxos/actions/runs/49412634907) est en cours de test.

SHA-256 de l’image amd64 de cet essai

```text
c724ae5928b8e4650c9f63de49e5a5935ede042fef361cfaebe58d9178a4ca3a
```

[Référence QEMU](https://github.com/Joss943/linxos/actions/runs/49346582679) et candidat, avec les mêmes scénarios. Chaque colonne décrit une exécution. Le temps de l’installation graphique est relevé toutes les 15 secondes.

| Mesure | Avant | Candidat | Écart |
|---|---:|---:|---:|
| ISO amd64, octets | 2 128 625 664 | 2 315 255 808 | +8,77 % |
| Installation graphique | 197 s | 122 s | −38,1 % |
| Installation chiffrée, moteur seul | 179 s | 84 s | −53,1 % |
| Démarrage UEFI, 4 Gio | 5,527 s | 6,512 s | +17,8 % |
| Démarrage BIOS, 384 Mio | 5,315 s | 6,354 s | +19,5 % |
| Démarrage chiffré, saisie comprise | 43,942 s | 47,161 s | +7,3 % |
| Windows UEFI, RAM utilisée / PSS des processus | 714 / 316 Mio | 696 / 316 Mio | −18 / 0 Mio |
| Windows BIOS, RAM utilisée / PSS des processus | 204 / 140 Mio | 210 / 141 Mio | +6 / +1 Mio |
| macOS chiffré, RAM utilisée / PSS des processus | 559 / 322 Mio | 573 / 322 Mio | +14 / 0 Mio |

L’installation dépasse la cible de 20 % de réduction sur ces essais. Le démarrage UEFI prend 0,985 s de plus. L’objectif de démarrage n’est donc pas atteint. Les nouveaux compteurs de services n’existaient pas sur la référence, ce qui empêche de conclure à une réduction de 15 % de la RAM du socle. Le démarrage à 384 Mio présente encore des services en échec. La marge de 26 232 422 octets respecte la limite de +10 % pour l’ISO.

## Mémoire des bureaux

L’[aperçu de référence](https://github.com/Joss943/linxos/actions/runs/49141335557) arrondissait chaque processus au Mio inférieur. Les deux premières colonnes chiffrées utilisent cette méthode pour comparer les versions. La dernière additionne les Kio avant arrondi. Le serveur Xvfb est exclu des trois mesures.

| Profil | Avant, ancienne méthode | Après, ancienne méthode | Après, somme précise |
|---|---:|---:|---:|
| Expert | 99 Mio | 97 Mio | 103,7 Mio |
| Windows 11 | 136 Mio | 118 Mio | 127,3 Mio |
| macOS Tahoe | 129 Mio | 126 Mio | 132,1 Mio |
| Lite | 74 Mio | 74 Mio | 77,1 Mio |

Les valeurs de session sont sous les seuils de 180, 250 et 300 Mio en environnement virtuel. Les anciens chiffres de 220, 290 et 345 Mo ne donnent pas une base reproductible pour calculer un gain. L’objectif initial de moins de 50 Mo pour le bureau complet dans QEMU reste à démontrer. L’[audit](AUDIT.md) sépare les consommations de la session, des services et de la machine entière.

## Fonctions livrées et preuves

| Fonction | Contrôle effectué | Documentation et captures |
|---|---|---|
| [Qogir, We10X et MacTahoe](docs/icones.md) | Lecture du thème Xfce, chargement des icônes GTK et contrôle de Rofi. | [Activités](web/img/2-expert-activites.png) · [Palette](web/img/2c-expert-palette.png) · [Dock](web/img/1-expert.png) |
| Brave Origin et ArtCraft | HTML, HTTP, HTTPS, DOCX, XLSX et PPTX dans quatre profils. Ouverture des trois fenêtres dans Xvfb. | [Versions et associations](docs/applications.md) · [WordCraft](web/img/wordcraft.png) · [GridCraft](web/img/gridcraft.png) · [DeckCraft](web/img/deckcraft.png) |
| Calcul local Rust | Calcul de `2*(3+4)` et copie de `14` depuis Spotlight. | [Guide](docs/calculatrice-hors-ligne.md) · [Spotlight](web/img/6b-macos-spotlight.png) |
| Douze réglages rapides | Mesure des grilles Rofi et clic sur le douzième bouton de rust-glass sous Vulkan logiciel. | [Guide](docs/reglages-rapides.md) · [Windows](web/img/5d-windows-reglages-rapides.png) · [macOS](web/img/6i-macos-verre.png) |
| Moniteur automatique | Affichage dans Expert, masquage dans Windows et macOS, préférence manuelle et migration de l’ancien réglage. | [Test](tests/moniteur.sh) · [Bureau Expert](web/img/2-expert-activites.png) |
| Connexion GTK | Remplacement du rendu GL par Cairo dans ce processus. Sous Xvfb, 111 à 73 Mio PSS, soit 34,2 % de moins. | [Comparaison](AUDIT.md) |
| Installation | Contrôle du journal privé et de l’absence du secret fictif. Mesure des phases de copie. | [Test](tests/journal-prive.sh) · [Journal](docs/journal-installation.md) |
| Retour arrière | Panne provoquée sur une copie du disque, démarrage de l’instantané, restauration, redémarrage, contrôle du fichier personnel, de LightDM et du pare-feu. | [Protocole](docs/restauration-qemu.md) · [Test](tests/retour-qemu.sh) |
| Diagnostic local FR/EN | État, historique, ports, export privé et refus d’écraser un fichier existant. | [Guide](docs/diagnostic.md) · [Test](tests/diagnostic.sh) |

L’[aperçu des quatre sessions](https://github.com/Joss943/linxos/actions/runs/49412634515) a réussi. Le [bureau Lite avec Thunar](web/img/8-lite-fenetre.png) a été contrôlé visuellement après isolation du serveur X de test. La [galerie](web/index.html) utilise les captures de ce même essai.

## Arbitrages et limites

- Le [panneau macOS](docs/reglages-rapides.md) applique rust-glass à son propre fond. Rofi prend le relais en mode performances ou sans matériel adapté. Mizzle exigeait un environnement Wayland différent. Aucun essai comparatif ne démontre que rust-glass consomme moins.
- La suite ArtCraft apporte les présentations. Les trois outils CLI supplémentaires ont été écartés pour réduire le volume installé. Les mises à jour d’ArtCraft nécessitent encore une révision des versions et empreintes. L’ouverture des fenêtres ne prouve pas la fidélité des documents complexes.
- Lite conserve son lanceur d’origine. Les associations d’applications sont communes. Les [écarts visuels](ECARTS.md) comprennent le survol de l’ancrage Windows, l’agrandissement du dock et les résultats groupés de Spotlight. La comparaison native au pixel près reste ouverte.
- Les changements de pile réseau et de compression zram ont été écartés faute de bénéfice mesuré. Les résultats ne qualifient ni les vieux processeurs sans SSE4.2, ni les pilotes NVIDIA, ni Secure Boot sur machine physique. La couverture QEMU du système est complétée par des essais de fonctions sous Xvfb. Chaque fonction ne dispose pas encore de sa propre mesure QEMU.

## Dix prochaines actions

Les durées sont des estimations de travail pour une personne disposant du matériel requis. Elles ne préjugent d’aucun gain de performance.

| Ordre | Action et résultat attendu | Charge |
|---:|---|---:|
| 1 | Proposer aux installations antérieures un contrôle local des journaux, sans imprimer de secrets. | 1 j |
| 2 | Exécuter trois fois les deux images avec la même sonde de services et comparer les médianes. | 1 j |
| 3 | Isoler le coût de chaque étape du démarrage UEFI et tester le cache des bibliothèques. | 1 j |
| 4 | Tester la restauration depuis GRUB sur un disque chiffré, avec contrôle du dossier personnel. | 2 j |
| 5 | Vérifier les mises à jour APT et la mise à niveau des trois paquets ArtCraft sur une installation existante. | 2 j |
| 6 | Vérifier Secure Boot, NVIDIA et le repli graphique sur deux machines physiques. | 2 j |
| 7 | Tester le navigateur et la suite avec 1 Gio et un processeur sans SSE4.2. | 1 j |
| 8 | Comparer les documents DOCX, XLSX et PPTX avant et après enregistrement sur un corpus public. | 2 j |
| 9 | Confronter les captures aux bureaux natifs à échelle identique, puis prototyper le survol de l’ancrage. | 3 j |
| 10 | Mesurer sur GPU le coût du panneau et d’un dock agrandi, y compris à deux facteurs d’échelle. | 2 j |

Voir aussi les [décisions](DECISIONS.md), la [feuille de route](ROADMAP.md) et les [notes de version](CHANGELOG.md).
