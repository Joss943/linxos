#!/bin/bash
# Préférences dans un profil temporaire, hors session graphique.
set -euo pipefail
export HOME=$(mktemp -d)
trap 'rm -rf "$HOME"' EXIT
unset DISPLAY
d=$HOME/.config/linxos
mkdir -p "$d"
moniteur() { bash paquets/linxos-desktop/usr/bin/linxos-interface --moniteur "$1"; }
etat() { test "$(moniteur etat)" = "$1"; }
etat on
echo windows > "$d/interface"
moniteur session
etat off
test ! -f "$d/sans-moniteur"
echo macos > "$d/interface"
etat off
moniteur on
etat on
echo expert > "$d/interface"
etat on
rm "$d/moniteur-preference"
touch "$d/sans-moniteur"
moniteur session
etat off
test "$(cat "$d/moniteur-preference")" = off
moniteur auto
etat on
test ! -f "$d/sans-moniteur"
echo "Préférences du moniteur vérifiées"
