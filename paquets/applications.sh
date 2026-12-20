#!/usr/bin/env bash
# Paquets amd64 pour les images de test, l'ISO et le dépôt APT (suite ArtCraft).
# Usage : paquets/applications.sh [--artcraft] DESTINATION
set -euo pipefail
artcraft_seul=0
if [ "${1:-}" = "--artcraft" ]; then
  artcraft_seul=1
  shift
fi
dest=${1:?répertoire de destination}
mkdir -p "$dest"
temp=$(mktemp -d)
trap 'rm -rf "$temp"' EXIT
obtenir() {
  local nom=$1 url=$2 somme=$3
  curl --proto '=https' --proto-redir '=https' -fLsS --retry 4 "$url" -o "$temp/$nom.deb"
  echo "$somme  $temp/$nom.deb" | sha256sum -c -
  test "$(dpkg-deb -f "$temp/$nom.deb" Package)" = "$nom"
  # live-build ne copie dans son dépôt que *_amd64.deb et *_all.deb.
  local arch version
  arch=$(dpkg-deb -f "$temp/$nom.deb" Architecture)
  version=$(dpkg-deb -f "$temp/$nom.deb" Version)
  [[ $arch == amd64 || $arch == all ]]
  install -m644 "$temp/$nom.deb" "$dest/${nom}_${version}_${arch}.deb"
}
if [ "$artcraft_seul" = 0 ]; then
  brave=https://brave-browser-apt-release.s3.brave.com/pool/main/b
  obtenir brave-keyring "$brave/brave-keyring/brave-keyring_1.20-1.deb" 9ea8725ad4241e4d30bc31b0d5213c7ce24b1dcd5247875b2de1bcba8c4e9b00
  obtenir brave-origin "$brave/brave-origin/brave-origin_1.101.63_amd64.deb" c4bafb42bc159ee495e134259b329d637c2fbd2e5d2cf5861b86317eb5f9f648
fi
craft() {
  obtenir "$1" "https://github.com/storytold/$1/releases/download/v$2/$1-$2-linux-x86_64.deb" "$3"
}
craft wordcraft 0.21.0 139cc656e75fb1a4c945dece297877d0c24c09138f58e58a0431965ff4b7b356
craft gridcraft 0.20.0 d1ef4643993a770c53bb9b884550dd991c79ba7e8f41174750b8769c6c062958
craft deckcraft 0.20.0 523211d540a89bf9e9750ed08dfe5b00a35a7c33e8b0fba3175d542601be58b7
