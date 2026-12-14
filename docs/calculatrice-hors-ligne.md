# Calculatrice hors ligne

La commande `linxos-calcul` ouvre un mode de calcul local dans Rofi. Dans l’interface macOS Tahoe, les expressions sont aussi reconnues par Spotlight (`Super+Espace`). Dans Expert, ouvrir la palette (`Super+Maj+P`) et choisir **Calcul : calculatrice hors ligne**.

Opérateurs : `+`, `-`, `*`, `/`, `%`, puissance `^`; parenthèses; signes unaires; décimales `.` ou `,`; constantes `pi` (ou `π`) et `e`. Les caractères `×`, `÷` et `−` sont aussi reconnus lors du collage. Taper `2*(3+4)`, puis Entrée. Lynx copie `14` et affiche une notification. Si la saisie correspond à une application, Spotlight la lance. Utiliser `linxos-calcul` pour forcer le calcul.

Le parseur Rust accepte uniquement la grammaire numérique documentée. Il ne passe pas l’expression à un shell. Les divisions par zéro, résultats non finis, expressions invalides ou supérieures à 256 octets sont refusées. La copie utilise `xclip` en X11; elle n’est pas un démon Lynx permanent.

Validation automatique avec les tests unitaires Rust; essai CLI `--eval`; frappe et copie de `2*(3+4)` dans Spotlight sous Xvfb; captures dans l’artefact d’aperçu. Si le test presse-papiers échoue, l’aperçu doit échouer.
