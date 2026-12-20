#!/bin/bash
set -euo pipefail
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
trap 'echo "ECHEC diagnostic.sh ligne $LINENO : $BASH_COMMAND" >&2' ERR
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
linxos-profil-sync --help | grep -q -- '--gui'
# Tests Vague 3 : outils complétés, raccourcis/lanceurs .desktop, chroot, clé USB, démarrage
LC_ALL=fr_FR.UTF-8 linxos-docteur --reparer-chroot | grep -q 'chroot'
linxos-vue-taches --help | grep -q 'Vue des tâches'
linxos-partage-local --help | grep -q 'partage'
linxos-cle-secours --help | grep -q -- '--lister-usb'
dd if=/dev/zero of="$tmp/fake.iso" bs=1 count=34000 2>/dev/null
printf 'CD001' | dd of="$tmp/fake.iso" bs=1 seek=32769 conv=notrunc 2>/dev/null
linxos-cle-secours --verifier "$tmp/fake.iso" | grep -q 'ISO valide'
if linxos-cle-secours --verifier "$tmp/profil.tar.zst" >/dev/null 2>&1; then exit 1; fi
mkdir -p "$tmp/h3/.config/autostart"
printf '[Desktop Entry]\nType=Application\nName=Test Auto\nExec=/bin/true\n' > "$tmp/h3/.config/autostart/test-auto.desktop"
HOME="$tmp/h3" XDG_CONFIG_HOME="$tmp/h3/.config" linxos-demarrage --lister | grep -q 'test-auto'
HOME="$tmp/h3" XDG_CONFIG_HOME="$tmp/h3/.config" linxos-demarrage --desactiver test-auto | grep -q 'desactive'
grep -q '^Hidden=true$' "$tmp/h3/.config/autostart/test-auto.desktop"
HOME="$tmp/h3" XDG_CONFIG_HOME="$tmp/h3/.config" linxos-demarrage --activer test-auto | grep -q 'active'
grep -q '^Hidden=false$' "$tmp/h3/.config/autostart/test-auto.desktop"
test -x /etc/NetworkManager/dispatcher.d/80-linxos-profil-ssid
for d in linxos-maj linxos-assistant linxos-restaurer-fichier linxos-profil-reseau \
         linxos-profil-sync linxos-demarrage linxos-partage-local linxos-cle-secours \
         linxos-energie linxos-capture linxos-espaces linxos-actions linxos-snippets \
         linxos-regles-fenetres linxos-presse-papiers; do
  test -f "/usr/share/applications/${d}.desktop"
done
# Tests Vague 4 : coins chauds C/Xlib opt-in, terminal profils, centre de notifications natif
linxos-coins-chauds --help | grep -q -- '--activer'
/usr/libexec/linxos/linxos-coins --help | grep -q 'coins chauds'
HOME="$tmp/h4" XDG_CONFIG_HOME="$tmp/h4/.config" linxos-coins-chauds --etat | grep -Fx 'inactif'
HOME="$tmp/h4" XDG_CONFIG_HOME="$tmp/h4/.config" linxos-coins-chauds --init | grep -q 'coins-chauds.conf'
linxos-terminal-profils --help | grep -q -- '--historique'
/usr/libexec/linxos/linxos-rapide --help | grep -q -- '--notifications'
# Tests Vague 5 : Menu Démarrer Windows 11 et Spotlight macOS natifs C/GTK3
/usr/libexec/linxos/linxos-menu --help | grep -q -- '--toutes'
/usr/libexec/linxos/linxos-spot --help | grep -q -- '--fichiers'
linxos-demarrer --help | grep -q -- '--rofi'
linxos-spotlight --help | grep -q -- '--rofi'
# Tests Vague 6 : Snap Layouts visuels (linxos-snap) et Vue des tâches / Mission Control (linxos-vue)
/usr/libexec/linxos/linxos-snap --help | grep -q -- '--choisir'
/usr/libexec/linxos/linxos-vue --help | grep -q -- '--macos'
linxos-dispositions --help | grep -q -- '--rofi'
linxos-vue-taches --help | grep -q -- '--rofi'
linxos-mission-control --help | grep -q -- '--rofi'
# Tests Vague 7 : Launchpad / Activités (linxos-grille) et Quick Look unifié (linxos-apercu)
/usr/libexec/linxos/linxos-grille --help | grep -q -- '--macos'
/usr/libexec/linxos/linxos-look --help | grep -q 'Quick Look'
linxos-activites --help | grep -q -- '--rofi'
linxos-apercu --help | grep -q -- '--externe'
# Tests Vague 8 (correctifs audit AUD-01..AUD-12) :
grep -q 'systemd-run' /usr/libexec/linxos/demarrage
grep -q '\*nvidia\*' /usr/bin/linxos-compositeur
grep -q '\*nvidia\*' /etc/X11/Xsession.d/62linxos-gtk4
[ "$(linxos-cle-secours --disque-racine '/dev/linxos-fictif3[/@]')" = "/dev/linxos-fictif3" ]
if [ "$(findmnt -no FSTYPE / 2>/dev/null || true)" = btrfs ]; then
  linxos-cle-secours --disque-racine | grep -Eq '^/dev/[a-zA-Z0-9_-]+$'
fi
grep -q 'set partage_local' /usr/share/linxos/parefeu.nft
grep -q 'flags timeout' /usr/share/linxos/parefeu.nft
grep -q 'type filter hook forward priority filter; policy drop;' /usr/share/linxos/parefeu.nft
if grep -q '/home/\*' /etc/NetworkManager/dispatcher.d/80-linxos-profil-ssid; then exit 1; fi
# Test chiffrement profil OpenPGP AES-256 / PBKDF2 600k + rejet mauvais mot de passe
printf 'MotDePasseTestLynx8!\n' > "$tmp/mdp-ok"
printf 'MauvaisMotDePasse\n' > "$tmp/mdp-ko"
HOME="$tmp/h1" XDG_CONFIG_HOME="$tmp/h1/.config" linxos-profil-sync --exporter "$tmp/profil-chiffre.tar.zst" --chiffrer --mdp-fichier "$tmp/mdp-ok"
linxos-profil-sync --verifier "$tmp/profil-chiffre.tar.zst" | grep -q 'chiffrée'
if HOME="$tmp/h5" XDG_CONFIG_HOME="$tmp/h5/.config" linxos-profil-sync --importer "$tmp/profil-chiffre.tar.zst" --mdp-fichier "$tmp/mdp-ko" >/dev/null 2>&1; then exit 1; fi
HOME="$tmp/h5" XDG_CONFIG_HOME="$tmp/h5/.config" linxos-profil-sync --importer "$tmp/profil-chiffre.tar.zst" --mdp-fichier "$tmp/mdp-ok"
grep -Fx 'expert' "$tmp/h5/.config/linxos/interface"
# Service D-Bus linxos-notifyd indépendant, enveloppe linxos-tumblerd et Palette Expert C/GTK3
test -f /usr/share/dbus-1/services/org.lynxos.Notifications.service
/usr/libexec/linxos/linxos-tumblerd --help | grep -q 'tumblerd'
/usr/libexec/linxos/linxos-pal --help | grep -q 'palette'
linxos-palette --help | grep -q -- '--rofi'
# Tests Vague 9 : Presse-papiers & Émojis natif C/GTK3 (linxos-clip), icônes symboliques et dconf sans démon
/usr/libexec/linxos/linxos-clip --help | grep -q 'emojis'
linxos-presse-papiers --help | grep -q -- '--rofi'
linxos-emojis --help | grep -q -- '--rofi'
for ic in linxos-controle-symbolic linxos-rapide-symbolic linxos-notifs-symbolic; do
  test -s "/usr/share/icons/hicolor/scalable/apps/$ic.svg"
done
grep -q "color-scheme='classic'" /etc/dconf/db/local.d/00-linxos
# Tests Vague 10 : Menu rapide Win+X & Sécurité Ctrl+Alt+Suppr (linxos-winx), À propos natif (linxos-apropos), Notifications unifiées
/usr/libexec/linxos/linxos-winx --help | grep -q -- '--securite'
/usr/libexec/linxos/linxos-apropos --help | grep -q 'propos'
env -u HOME linxos-menu-rapide --help | grep -q -- '--rofi'
env -u HOME linxos-a-propos --help | grep -q -- '--zenity'
env -u HOME linxos-notifications --help | grep -q -- '--rofi'
test -f /usr/share/applications/linxos-apropos.desktop
test -f /usr/share/applications/linxos-rapide.desktop
# Tests Vague 11 : boot rapide, I/O schedulers, initramfs zstd, WirePlumber audio/BT, Gaming linxos-exe, BUG-11 Finder, batterie
grep -q '^vm\.dirty_ratio = 8$' /etc/sysctl.d/99-linxos-ram.conf
test -s /etc/udev/rules.d/60-linxos-ioschedulers.rules
test -s /etc/security/limits.d/90-linxos-esync.conf
grep -q '^COMPRESS=zstd$' /etc/initramfs-tools/conf.d/linxos.conf
test -s /etc/wireplumber/wireplumber.conf.d/50-linxos-audio.conf
linxos-exe --help | grep -q -- '--jeu'
linxos-ancrage --help | grep -q 'toujours-dessus'
test -f /usr/share/applications/org.xfce.xfdesktop.desktop
grep -q 'batterie-seuil' /usr/sbin/linxos-entretien
echo LYNX_DIAGNOSTIC_OK
