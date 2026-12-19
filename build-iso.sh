#!/usr/bin/env bash
# Construit l'ISO de Lynx OS (Debian 13) dans ce dossier.
# live-build tourne dans un conteneur Debian : rien n'est installé sur ton Fedora.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

echo "==> Construction de Lynx OS (20 à 60 min, mot de passe sudo demandé)"
# Rendre les fichiers à l'utilisateur, même si la construction échoue
trap 'sudo chown -R "$(id -u):$(id -g)" . 2>/dev/null || true' EXIT

# --network host : le conteneur utilise directement la connexion du PC
# (le réseau virtuel de podman en root ne résout pas toujours les noms de domaine)
sudo podman run --rm --privileged --network host \
  -v "$PWD":/linxos:Z -w /linxos \
  docker.io/library/rust:1-trixie bash -c '
    set -e
    export DEBIAN_FRONTEND=noninteractive
    apt-get update --error-on=any
    apt-get install -y live-build debootstrap ca-certificates \
      dpkg-dev librsvg2-bin git sassc libglib2.0-dev-bin libxml2-utils gtk-update-icon-cache gcc pkg-config libgtk-3-dev libx11-dev libxext-dev libxrandr-dev
    paquets/preparer-iso.sh
    lb clean   # garde cache/ : les paquets déjà téléchargés ne sont pas retéléchargés
    lb config
    MKSQUASHFS_OPTIONS="-b 1M" lb build
  '

ISO=$(ls -1 linxos*.iso 2>/dev/null | head -1 || true)
if [ -n "$ISO" ]; then
  python3 paquets/generer-torrent.py "$ISO" --magnet MAGNET.txt || true
  sha256sum "$ISO" "${ISO}.torrent" 2>/dev/null | tee SHA256SUMS || sha256sum "$ISO" | tee SHA256SUMS
  echo
  echo "ISO prête : $PWD/$ISO ($(du -h "$ISO" | cut -f1))"
  [ -f "${ISO}.torrent" ] && echo "Torrent prêt : $PWD/${ISO}.torrent"
  echo "Écris-la sur une clé USB avec « Impression de médias Fedora » ou GNOME Disques."
else
  echo "Échec : regarde build.log" >&2; exit 1
fi
