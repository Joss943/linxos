#!/usr/bin/env bash
# Prépare la construction de l'ISO : paquets Lynx + réglages d'allègement
# appliqués avant l'installation des paquets. À lancer dans Debian 13.
set -euo pipefail
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
cd "$ROOT"
paquets/build-debs.sh "${1:-}"
rm -rf config/packages.chroot config/includes.chroot_before_packages
mkdir -p config/packages.chroot
cp $(ls dist/*.deb | grep -v linxos-expert) config/packages.chroot/
# Installateur (Calamares) : images du lynx
B=config/includes.chroot_after_packages/etc/calamares/branding/lynx
rsvg-convert -w 128 -h 128 paquets/linxos-desktop/usr/share/icons/hicolor/scalable/apps/linxos-logo.svg -o "$B/lynx-logo.png"
rsvg-convert -w 480 docs/logo.svg -o "$B/welcome.png"
# Marqueur : linxos-base n'active pas le dépôt Lynx pendant la construction
install -Dm644 /dev/null config/includes.chroot_before_packages/etc/linxos-construction-iso
for f in etc/apt/apt.conf.d/99-linxos-leger etc/dpkg/dpkg.cfg.d/01-linxos-leger; do
  install -Dm644 "paquets/linxos-base/$f" "config/includes.chroot_before_packages/$f"
done
