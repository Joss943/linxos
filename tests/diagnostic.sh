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
LC_ALL=fr_FR.UTF-8 linxos-docteur --securite > "$tmp/sec-fr"
grep -q 'Synthèse sécurité' "$tmp/sec-fr"
LC_ALL=C linxos-docteur --securite > "$tmp/sec-en"
grep -q 'Security summary' "$tmp/sec-en"
LC_ALL=fr_FR.UTF-8 linxos-docteur --disque > "$tmp/dk"
grep -q 'Racine /' "$tmp/dk"
LC_ALL=fr_FR.UTF-8 linxos-docteur --batterie > "$tmp/bat"
test -s "$tmp/bat"
# Tests des outils Bloc B / Bloc C hors ligne
linxos-lanceur snippets | grep -q 'Date du jour'
linxos-lanceur snippet-texte date | grep -Eq '^[0-9]{4}-[0-9]{2}-[0-9]{2}$'
linxos-lanceur emojis fusee | grep -q '🚀'
linxos-lanceur liste intelligents | grep -q .
mkdir -p "$tmp/home/Documents"
printf 'test recent\n' > "$tmp/home/Documents/rapport-lynx.txt"
HOME="$tmp/home" linxos-lanceur recents 5 | grep -q 'rapport-lynx.txt'
[ "$(/usr/libexec/linxos/linxos-calcul-mode --eval '15% de 240')" = 36 ]
[ "$(/usr/libexec/linxos/linxos-calcul-mode --eval '#38a3f0 in rgb')" = "rgb(56, 163, 240)" ]
/usr/libexec/linxos/linxos-calcul-mode --eval 'heure tokyo' | grep -q 'Tokyo'
/usr/libexec/linxos/linxos-calcul-mode --eval 'uuid' | grep -Eq '^[0-9a-f]{8}-[0-9a-f]{4}-4'
HOME="$tmp/home" linxos-actions --lister | grep -q 'concentration'
HOME="$tmp/home" linxos-actions --init > /dev/null
test -s "$tmp/home/.config/linxos/actions.toml"
HOME="$tmp/home" linxos-regles-fenetres --init > /dev/null
HOME="$tmp/home" linxos-regles-fenetres --lister | grep -q 'xfce4-terminal'
env -u HOME linxos-assistant --recommandations | grep -q '|'
linxos-profil-reseau --actuel | grep -Eq '^(maison|bureau|public)$'
env -u HOME linxos-profil-reseau --actuel | grep -Eq '^(maison|bureau|public)$'
linxos-energie etat | grep -Eq '^(performance|equilibre|economie)$'
env -u HOME linxos-energie etat | grep -Eq '^(performance|equilibre|economie)$'
linxos-maj --help | grep -q -- '--verifier'
# Test restauration fichier par fichier sur instantané synthétique
mkdir -p "$tmp/snaps/1/etc"
printf 'date=2026-12-15 10:00\nraison=installation\n' > "$tmp/snaps/1.info"
printf 'contenu-temoin\n' > "$tmp/snaps/1/etc/exemple.conf"
LINXOS_INSTANTANES_DIR="$tmp/snaps" linxos-restaurer-fichier --lister | grep -q '^1	'
LINXOS_INSTANTANES_DIR="$tmp/snaps" linxos-restaurer-fichier --chercher exemple | grep -q '/etc/exemple.conf'
LINXOS_INSTANTANES_DIR="$tmp/snaps" linxos-restaurer-fichier --restaurer 1 /etc/exemple.conf "$tmp/restaure.conf"
grep -Fx 'contenu-temoin' "$tmp/restaure.conf"
# Test synchronisation profil hors ligne (export, vérification, import)
mkdir -p "$tmp/h1/.config/linxos" "$tmp/h2/.config"
printf 'expert\n' > "$tmp/h1/.config/linxos/interface"
printf '4\n' > "$tmp/h1/.config/linxos/mosaique-marge"
HOME="$tmp/h1" XDG_CONFIG_HOME="$tmp/h1/.config" linxos-profil-sync --exporter "$tmp/profil.tar.zst"
linxos-profil-sync --verifier "$tmp/profil.tar.zst" | grep -q 'linxos/interface'
HOME="$tmp/h2" XDG_CONFIG_HOME="$tmp/h2/.config" linxos-profil-sync --importer "$tmp/profil.tar.zst"
grep -Fx 'expert' "$tmp/h2/.config/linxos/interface"
grep -Fx '4' "$tmp/h2/.config/linxos/mosaique-marge"
echo LYNX_DIAGNOSTIC_OK
