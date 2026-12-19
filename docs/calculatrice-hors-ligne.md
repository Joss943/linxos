# Calculatrice, convertisseur et recherche hors ligne

La commande `linxos-calcul` ouvre un mode de calcul local dans Rofi. Dans l’interface macOS Tahoe, Spotlight (`Super+Espace`) intègre directement les calculs, les conversions d’unités/bases, la recherche locale de fichiers (`f <terme>`, `~/...` ou `Alt+1`), les commandes système (`> ...` ou `Alt+2`) et l’historique du presse-papiers (`cb`). Dans Expert, la palette (`Super+Maj+P`) donne accès au même calculateur, à la recherche de fichiers et à toutes les commandes système.

## Calculatrice scientifique et convertisseur (Rust)

Binaire autonome `linxos-calcul-mode` (bibliothèque standard Rust uniquement, `#![forbid(unsafe_code)]`, aucun shell ni démon) :

- **Opérateurs et constantes** : `+`, `-`, `*`, `/`, `%`, puissance `^` (associative à droite), parenthèses, signes unaires, décimales `.` ou `,`, symboles `×`, `÷`, `−`, préfixe optionnel `=`, constantes `pi` (`π`) et `e`.
- **Fonctions scientifiques** : `sqrt`, `abs`, `sin`, `cos`, `tan`, `ln`, `log`, `log10`, `log2`, `exp`, `round`, `floor`, `ceil`.
- **Bases numériques** : littéraux `0x...`, `0b...`, `0o...` et conversions (`255 in hex` → `0xff`, `10 en bin` → `0b1010`, `0xff to dec` → `255`, `oct`).
- **Pourcentages naturels** : `15% de 240` → `36`, `20% of 85` → `17`, `120 + 20%` → `144`, `200 - 15%` → `170`.
- **Couleurs CSS** : `#38a3f0 in rgb` → `rgb(56, 163, 240)`, `#ff0000 in hsl` → `hsl(0, 100%, 50%)`, `rgb(56, 163, 240) in hex` → `#38a3f0`.
- **Horloges mondiales hors ligne (24 villes)** : `heure tokyo`, `time utc`, `heure paris`, `time nyc`, `heure sydney`… sans base réseau.
- **Générateurs cryptographiques et dates** : `mdp` / `mdp 24` (mot de passe aléatoire via `/dev/urandom`, jamais écrit sur disque), `uuid` (UUID v4), `+30 jours`, `-7 days`, `dans 14 jours`, `semaine` (numéro ISO).
- **Conversions d’unités hors ligne** (`in`, `en`, `to`) :
  - Températures : `c`, `f`, `k` (`25 c in f` → `77 °F`)
  - Longueurs : `mm`, `cm`, `m`, `km`, `in`, `ft`, `yd`, `mi`
  - Masses : `mg`, `g`, `kg`, `t`, `oz`, `lb`
  - Données (SI et binaire) : `o`/`b`, `ko`/`kb`, `mo`/`mb`, `go`/`gb`, `to`/`tb`, `kio`/`kib`, `mio`/`mib`, `gio`/`gib`, `tio`/`tib`
  - Durées : `ms`, `s`, `min`, `h`, `j`/`d`
  - Vitesses : `m/s`, `km/h`, `mph`, `kt`

Les divisions par zéro, résultats non finis, fonctions hors domaine (`sqrt(-1)`, `ln(0)`), expressions invalides ou supérieures à 256 octets sont refusées. La validation copie le résultat dans le presse-papiers via `xclip`.

## Recherche locale, snippets, emojis et routines

- **Fichiers (`f <terme>`)** : `linxos-lanceur fichiers [REQUÊTE]` parcourt `$HOME` hors ligne (profondeur et volume bornés, tri par date de modification, exclusion des dossiers cachés, caches, `node_modules` et `target`) sans aucun démon ni base d’index permanente (0 Mo de RAM au repos). Depuis la liste Rofi de Spotlight (`Alt+1`), `Alt+1` ouvre un aperçu rapide hors ligne (`linxos-apercu`) et `Entrée` ouvre le fichier.
- **Snippets TOML (`s` / `Super+Maj+K`)** : `linxos-lanceur snippets` lit `~/.config/linxos/snippets.toml` (variables `{{date}}`, `{{heure}}`) et copie l’extrait sélectionné.
- **Emojis hors ligne (`e` / `Win+.`)** : `linxos-lanceur emojis` filtre 96 emojis courants en français et en anglais.
- **Routines enchaînables (`a` / `Super+Maj+A`)** : `linxos-actions` exécute des suites d’actions déclarées dans `~/.config/linxos/actions.toml`.

## Validation automatique

Tests unitaires Rust (`cargo test --offline` sur `linxos-lanceur` et `linxos-calcul-mode`), contrôles CLI `--eval` (`2*(3+4)`, `sqrt(144)`, `25 c in f`, `255 in hex`), tests `linxos-lanceur fichiers`, `snippets`, `snippet-texte`, `emojis`, `linxos-actions`, et frappe/copie réelle de `2*(3+4)` → `14` dans Spotlight sous Xvfb.
