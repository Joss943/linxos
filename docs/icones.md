# Icônes des profils Lynx OS

Le réglage **Apparence Lynx** applique les icônes du profil choisi. Windows et macOS changent de variante en mode clair, sombre ou automatique. Le thème des fenêtres, le curseur et les icônes sont des réglages distincts. Certaines applications, notamment Brave Origin et ArtCraft, fournissent leur propre logo.

| Interface | Nom dans Xfce | Source du thème |
|---|---|---|
| Expert | `Qogir-Dark` | [Qogir de vinceliuice](https://github.com/vinceliuice/Qogir-icon-theme/tree/c633057ba0d27a504b3255144071c9691ed0264a) |
| Windows 11 | `We10X` ou `We10X-dark` | [We10X de yeyushengfan258](https://github.com/yeyushengfan258/We10X-icon-theme/tree/0f52ff2dce554146f8f76ab2c7a5968fd773400d) |
| macOS | `MacTahoe` ou `MacTahoe-dark` | [MacTahoe de vinceliuice](https://github.com/vinceliuice/MacTahoe-icon-theme/tree/839848b9a8a38a92a6936e30c4abe35cc6f2546d) |
| Lite | Conflux dans Enlightenment | Réglage conservé |

## Comptes existants

La migration a lieu à la première connexion après installation des nouveaux paquets `linxos-desktop` et `linxos-interfaces`. Elle reconnaît les anciennes valeurs Expert Sevi-dark, Conflux et Adwaita, ainsi que Win11 et Fluent pour Windows. Elle conserve la variante sombre de Windows. Elle ne distingue pas une valeur par défaut d’un choix personnel portant exactement le même nom. Les autres noms de thèmes restent en place. Le fichier `~/.config/linxos/icones-qogir-we10x` empêche une nouvelle migration lors des connexions suivantes.

## Vérification

Sous Xfce, exécuter `xfconf-query -c xsettings -p /Net/IconThemeName` dans le terminal. Ouvrir le gestionnaire de fichiers et comparer avec les [captures du README](../README.md#captures-des-quatre-interfaces). Dans Expert, la touche Super ouvre Activités et Super+Maj+P affiche la palette. Sous Windows, la touche Super ouvre Démarrer.

Si des icônes manquent, vérifier que les deux paquets Lynx sont à jour puis fermer et rouvrir la session. Si un autre thème avait été choisi, l’onglet **Icônes** de l’outil **Apparence** de Xfce permet de sélectionner le thème sans réinitialiser le bureau. Une nouvelle sélection complète du profil via **Apparence Lynx** applique ses réglages par défaut.

Le [script de construction](../paquets/themes.sh) fixe la révision des trois thèmes et vérifie leurs fichiers de licence. Qogir Dark partage ses ressources avec Qogir. Le lien du dossier des préférences de We10X est relatif pour continuer à fonctionner hors du répertoire de compilation. Aucun téléchargement de thème à la connexion.
