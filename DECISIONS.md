# Décisions — sprint interfaces

## Périmètre et méthode

- **Base** : `main` à `f97d554`; toutes les modifications sur `sprint-interfaces`. La branche `review` sera créée après les validations, sans fusion vers `main`.
- **Lite** : aucun changement de thème, disposition, lanceur ou raccourci. Le workflow existant lance Enlightenment Lite et vérifie sa capture et sa mesure de processus ; on conserve ce contrôle.
- **Mesures** : utiliser PSS par processus. Exclure le processus artificiel `Xvfb` des totaux de session et publier séparément le total avec serveur, car Xvfb ajoute environ 100 Mo au rapport CI. Ne pas comparer PSS avec le champ `used` de `free -m`.
- **Fidélité** : ne pas déclarer une interface « au pixel près » sans capture de l’OS d’origine dans les mêmes conditions. Les sources HIG et les captures Lynx seules ne suffisent pas à prouver la parité.

## Calculatrice

- Parseur Rust autonome, bibliothèque standard uniquement : `+ - * / % ^`, parenthèses, signe unaire, décimales point/virgule, `pi` et `e`.
- Refuser l’infini, NaN, la division par zéro, les entrées mal formées et les expressions de plus de 256 octets. Aucun passage par `sh`, `eval`, Python ou un service réseau.
- Rofi transmet le résultat via une métadonnée `info`; le mode la revalide puis la copie avec `xclip`. La commande est accessible depuis le Spotlight macOS et la palette Expert.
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
- L’effet Liquid Glass, le dock agrandi, les résultats Spotlight groupés/aperçus, Mission Control et le Snap Layout flyout au survol sont reportés faute de comparaison native côte à côte et de tests de comportement suffisants. Voir `ECARTS.md`.

## Demandes système reçues pour le sprint suivant

- Remplacer AbiWord + Gnumeric par FreeOffice et Epiphany par Brave Origin sur toutes les interfaces, sur une branche dédiée `sprint-systeme`.
- Recherche préalable : FreeOffice officiel est distribué sous licence SoftMaker propriétaire; le `.deb` HEAD mesuré fait 167 839 604 octets. Brave Origin est présenté officiellement comme gratuit sous Linux et fournit le paquet `brave-origin`; le `.deb` stable 1.101.63 mesuré fait 143 492 072 octets.
- **Décision à prendre sur `sprint-systeme`** : comparer le coût net après retrait des paquets existants, conserver un dépôt officiel signé et tester l’installation hors ligne dans QEMU. Ne pas traiter les tailles download comme taille ISO installée; la limite ISO +10 % est vérifiée sur l’artefact reconstruit.
