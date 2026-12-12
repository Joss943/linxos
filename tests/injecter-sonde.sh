#!/bin/sh
# Test QEMU seulement : installe la sonde de mémoire dans un disque installé monté ($1).
set -e
R=$1; D=$(dirname "$0")
install -Dm755 "$D/sonde-memoire.sh" "$R/usr/local/sbin/sonde-memoire"
printf '[Unit]\nDescription=Sonde memoire (test)\n[Service]\nExecStart=/usr/local/sbin/sonde-memoire\n[Install]\nWantedBy=multi-user.target\n' \
  > "$R/etc/systemd/system/sonde-memoire.service"
mkdir -p "$R/etc/systemd/system/multi-user.target.wants"
ln -sf /etc/systemd/system/sonde-memoire.service "$R/etc/systemd/system/multi-user.target.wants/sonde-memoire.service"
