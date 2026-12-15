#!/bin/bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
LC_ALL=C linxos-docteur --etat > "$tmp/en"
grep -q '^UEFI boot = ' "$tmp/en"
LC_ALL=fr_FR.UTF-8 linxos-docteur --export "$tmp/fr"
test "$(stat -c %a "$tmp/fr")" = 600
grep -q '^Démarrage UEFI = ' "$tmp/fr"
if grep -Eq '([0-9]+\.){3}[0-9]+|/home/|SSID|Commandline:|@' "$tmp/fr"; then exit 1; fi
if linxos-docteur --export "$tmp/fr"; then exit 1; fi
linxos-docteur --historique > "$tmp/paquets"
test -s "$tmp/paquets"
test "$(wc -l < "$tmp/paquets")" -le 50
LC_ALL=C linxos-docteur --ports > "$tmp/ports"
grep -q Netid "$tmp/ports"
LC_ALL=C linxos-docteur --materiel > "$tmp/mat-en"
grep -q '^CPU = ' "$tmp/mat-en"
grep -q '^RAM = ' "$tmp/mat-en"
LC_ALL=fr_FR.UTF-8 linxos-docteur --materiel > "$tmp/mat-fr"
grep -q '^Processeur = ' "$tmp/mat-fr"
grep -q '^Mémoire vive = ' "$tmp/mat-fr"
LC_ALL=fr_FR.UTF-8 linxos-docteur --journaux-anciens > "$tmp/jlog"
test -s "$tmp/jlog"
echo LYNX_DIAGNOSTIC_OK
