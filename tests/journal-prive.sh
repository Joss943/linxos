#!/bin/bash
# Vérifier le journal avant tout export, sans afficher la ligne fautive.
set -euo pipefail
test -s "$1"
test "$(stat -c '%u:%a' "$1")" = 0:600
LC_ALL=C awk 'index($0,"lynxtest") {exit 1}' "$1" || {
  echo "Secret de test détecté dans le journal de l’installation" >&2
  exit 1
}
echo "Journal privé vérifié"
