# Décisions — sprint interfaces

## Périmètre et méthode

- **Base** : `main` à `f97d554`; toutes les modifications sur `sprint-interfaces`. La branche `review` sera créée après les validations, sans fusion vers `main`.
- **Lite** : aucun changement de thème, disposition, lanceur ou raccourci. Le workflow existant lance Enlightenment Lite et vérifie sa capture et sa mesure de processus ; on conserve ce contrôle.
- **Mesures** : utiliser PSS par processus. Exclure le processus artificiel `Xvfb` des totaux de session et publier séparément le total avec serveur, car Xvfb ajoute environ 100 Mo au rapport CI. Ne pas comparer PSS avec le champ `used` de `free -m`.
- **Fidélité** : ne pas déclarer une interface « au pixel près » sans capture de l’OS d’origine dans les mêmes conditions. Les sources HIG et les captures Lynx seules ne suffisent pas à prouver la parité.

## Calculatrice

- Parseur Rust autonome, bibliothèque standard uniquement : `+ - * / % ^`, parenthèses, signe unaire, décimales point/virgule, `pi` et `e`.
- Refuser l’infini, NaN, la division par zéro, les entrées mal formées et les expressions de plus de 256 octets. Aucun passage par `sh`, `eval`, Python ou un service réseau.
- Rofi renvoie un index et le texte du filtre. Une saisie libre passe au parseur Rust sur Entrée, puis le résultat est copié avec `xclip`. La commande est accessible depuis le Spotlight macOS et la palette Expert.
- **Alternative écartée** : `bc` / `eval` / service Python. Ils ajoutent un interpréteur ou un démon au chemin de calcul ; le parseur Rust évite l’exécution de code.

## Réglages rapides

- Recomposer les 12 actions existantes en grille 2 colonnes × 6 lignes, largeur 440 px, sans nouveau moteur ni dépendance. Préserver l’ordre des entrées afin de ne pas casser les raccourcis d’index internes.
- Cette étape rapproche la géométrie des tuiles Windows/macOS, mais n’ajoute pas de curseurs dédiés pour volume et luminosité. L’interface ne prétendra pas être une reproduction complète du Centre de contrôle Windows ou macOS.

## Moniteur de bureau

- Valeur automatique au premier usage : affiché pour Expert, masqué pour Windows et macOS afin de réduire le bruit visuel et les processus de ces deux profils.
- `~/.config/linxos/moniteur-preference` persiste `auto`, `on` ou `off`. Les commandes existantes `--moniteur on|off|bascule` restent manuelles et persistantes. `--moniteur auto` rétablit le choix du profil.
- L’entrée XDG de session passe par un court lanceur de profil qui respecte ce choix, au lieu de démarrer toujours le processus. La session Lite continue son démarrage actuel par son script propre.
- Migration : si une ancienne configuration possède déjà `sans-moniteur` sans préférence, considérer ce fichier comme le choix manuel `off`. Si aucun état n’existe, écrire `auto` avant d’appliquer le profil, afin que le masquage automatique Windows/macOS ne soit pas pris à tort pour un choix manuel.
- Le démarrage de Lite n’appelle pas cette nouvelle sélection de profil ; aucun changement visuel Lite n’est demandé.

## Écarts et nouveautés OS

- Tahoe 26 a remplacé Launchpad par une nouvelle expérience Apps dans macOS ; le brief demandant à la fois Tahoe exact et un Launchpad paginé est contradictoire. Garder la grille d’applications Lynx comme option de valeur, mais ne pas la présenter comme une reproduction fidèle de Tahoe.
- Le verre à l’échelle de toute la session, le dock agrandi, les résultats Spotlight groupés/aperçus, Mission Control et le Snap Layout flyout au survol sont reportés faute de comparaison native côte à côte et de tests de comportement suffisants. Voir `ECARTS.md`.

## Rendu macOS et applications

Le centre de contrôle utilise rust-glass à la demande. Mizzle exige un compositeur Wayland avec layer-shell. Le maintien de X11 permet de garder les raccourcis et les anciens pilotes. La comparaison de mémoire entre Mizzle et rust-glass reste ouverte.

La demande finale retient WordCraft, GridCraft et DeckCraft en version Linux native, avec Brave Origin sur les quatre profils. Les variantes web nécessiteraient un hébergement local et compliqueraient l’ouverture depuis le gestionnaire de fichiers. Les versions et les limites sont décrites dans [Applications](docs/applications.md).

## Installation et confidentialité

Les traces détaillées de Bash exposaient les valeurs développées des commandes, y compris les secrets utilisés par le chiffrement et la création du compte. Le journal conserve la sortie normale des programmes et des marqueurs de durée. Désactiver le traçage sur l’ensemble de l’installation couvre aussi les futurs appels impliquant un secret. Le fichier est privé et les tests n’exportent que les durées filtrées. Voir le [manuel Bash, option -x](https://man7.org/linux/man-pages/man1/bash.1.html).

Sur une source SquashFS montée directement, tester [unsquashfs](https://manpages.debian.org/trixie/squashfs-tools/unsquashfs.1.en.html) avec erreurs strictes et conservation des attributs étendus. Une erreur pendant l’extraction arrête l’installation. Éviter de mélanger les résultats de deux copies après une défaillance. Le chemin traditionnel reste sélectionné avant la copie si les conditions ne sont pas réunies. Les pilotes, Secure Boot, la disposition Btrfs et la génération des instantanés sont conservés.

## Thèmes d’icônes

Le [choix par profil](docs/icones.md) suit les demandes les plus récentes. Qogir Dark partage les icônes d’applications de Qogir, les pictogrammes sombres de We10X suivent le réglage de Windows et les deux variantes MacTahoe restent utilisées. Les trois sources sont fixées à une révision précise. Les icônes s’installent à la construction et ne nécessitent aucun processus permanent. Le démarrage et le thème de Lite restent inchangés.

## Publication en un fichier

L’ISO précédente mesurait 2 316 091 392 octets, au-dessus de la [limite de GitHub Releases](https://docs.github.com/en/repositories/releasing-projects-on-github/about-releases#storage-and-bandwidth-quotas). La construction s’arrête désormais si le fichier atteint 2 Gio. Le [filtre de construction](config/hooks/normal/0510-linxos-fonds.hook.chroot) enlève les quinze fichiers de fond d’écran Enlightenment de plus de 8 Mio, soit 391 633 671 octets avant compression dans la version inspectée. Les huit plus petits restent disponibles.

Le profil Lite utilise déjà le fond Lynx. Son script reste identique. Pour retrouver les photos facultatives après installation, utiliser `sudo apt install --reinstall enlightenment-data` avec une connexion réseau. Aucun filtre permanent ne bloque ces fichiers. Wine 32 et 64 bits, les micrologiciels, les applications et les thèmes sont conservés.
