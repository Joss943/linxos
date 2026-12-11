#!/usr/bin/env bash
# Crée la clé qui signe le dépôt de paquets LinX OS (à lancer une seule fois).
#  - la clé publique va dans le paquet linxos-base (les PC LinX lui font confiance)
#  - la clé privée est envoyée dans les secrets GitHub (LINXOS_GPG_KEY), pour que
#    GitHub Actions signe le dépôt ; une copie de sauvegarde est gardée dans ~/.linxos/
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")/.."
REPO=Joss943/linxos
PUB=paquets/linxos-base/usr/share/keyrings/linxos-archive-keyring.gpg
if [ -s "$PUB" ]; then echo "Une clé existe déjà ($PUB). Rien à faire."; exit 0; fi

export GNUPGHOME; GNUPGHOME=$(mktemp -d); chmod 700 "$GNUPGHOME"
trap 'rm -rf "$GNUPGHOME"' EXIT
gpg --batch --quiet --passphrase '' --quick-gen-key \
  "LinX OS - dépôt de paquets <https://github.com/Joss943/linxos>" ed25519 sign 0
FPR=$(gpg --batch --list-keys --with-colons | awk -F: '/^fpr/{print $10; exit}')

mkdir -p "$(dirname "$PUB")"
gpg --batch --export "$FPR" > "$PUB"

mkdir -p ~/.linxos && chmod 700 ~/.linxos
gpg --batch --armor --export-secret-keys "$FPR" > ~/.linxos/cle-privee-depot.asc
chmod 600 ~/.linxos/cle-privee-depot.asc
gh secret set LINXOS_GPG_KEY --repo "$REPO" < ~/.linxos/cle-privee-depot.asc

echo
echo "Clé créée. Empreinte : $FPR"
echo "Clé publique  : $PUB"
echo "Sauvegarde    : ~/.linxos/cle-privee-depot.asc (garde-la précieusement, ne la partage pas)"
echo "Secret GitHub : LINXOS_GPG_KEY"
