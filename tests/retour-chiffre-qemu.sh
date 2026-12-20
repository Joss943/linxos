#!/usr/bin/env bash
# Test QEMU de restauration Btrfs réelle sur disque chiffré LUKS2 (chiffre.img).
# Uniquement dans le runner GitHub, après la création de chiffre.img.
set -euo pipefail
[[ ${GITHUB_ACTIONS:-} == true && -f chiffre.img && ! -L chiffre.img ]]
dir=$(mktemp -d)
image="$dir/retour-chiffre.img"
cp --reflink=auto --sparse=always chiffre.img "$image"
boucle=$(sudo losetup -fP --show "$image")
top="$dir/top"
bootd="$dir/boot"
mkdir -p "$top" "$bootd"
fermer() {
  if mountpoint -q "$bootd"; then sudo umount "$bootd"; fi
  if mountpoint -q "$top"; then sudo umount "$top"; fi
  if [ -e /dev/mapper/retour_crypt ]; then sudo cryptsetup close retour_crypt; fi
  sudo losetup -d "$boucle"
}
trap fermer EXIT
printf 'lynxtest' | sudo cryptsetup open --key-file=- "${boucle}p4" retour_crypt
sudo mount "${boucle}p3" "$bootd"
sudo mount -t btrfs -o subvolid=5 /dev/mapper/retour_crypt "$top"
cfg="$bootd/grub/grub.cfg"
origine="$top/@instantanes/1"
sudo test -x "$origine/usr/bin/linxos-docteur"
sudo test -s "$cfg"
menu=$(sudo awk -F"'" '/^submenu .Instantanés de Lynx OS/{print $2;exit}' "$cfg")
item=$(sudo awk -F"'" '/menuentry .Instantané 1 :/{print $2;exit}' "$cfg")
[[ -n $menu && -n $item ]]
printf "\nset default='%s>%s' # LYNX_CI_ONCE\nset timeout=1 # LYNX_CI_ONCE\n" "$menu" "$item" | sudo tee -a "$cfg"
sudo install -Dm755 tests/diagnostic.sh "$origine/usr/local/sbin/diagnostic-ci"
sudo install -Dm755 tests/retour-invite.sh "$origine/usr/local/sbin/retour-invite"
sudo tee "$origine/etc/systemd/system/retour-test.service" >/dev/null <<'EOF'
[Unit]
After=local-fs.target
[Service]
Type=simple
ExecStart=/usr/local/sbin/retour-invite
StandardOutput=tty
StandardError=tty
TTYPath=/dev/ttyS0
EOF
sudo ln -s ../retour-test.service "$origine/etc/systemd/system/multi-user.target.wants/"
echo lynx-ci | sudo tee "$top/@home/temoin-ci"
sudo mv "$top/@/usr/bin/linxos-docteur" "$top/@/usr/bin/linxos-docteur.casse"
sudo test ! -e "$top/@/usr/bin/linxos-docteur"
fermer
trap - EXIT

opts=()
if [[ -w /dev/kvm ]]; then opts=(-enable-kvm -cpu host); fi
log=captures/retour-chiffre.log
: > "$log"
sock=/tmp/qret-chiffre.sock
rm -f "$sock"
k() { for t in "$@"; do echo "sendkey $t" | socat - "UNIX-CONNECT:$sock" >/dev/null 2>&1 || return 1; sleep 0.35; done; }

timeout 420 qemu-system-x86_64 "${opts[@]}" -m 3072 -smp 2 -vga std \
  -drive "file=$image,format=raw" -nic none -serial "file:$log" -display none \
  -monitor "unix:$sock,server,nowait" &
QPID=$!
trap 'kill "$QPID" 2>/dev/null || true; rm -f "$sock" "$image"; rmdir "$top" "$bootd" "$dir" 2>/dev/null || true' EXIT

# 1. Déverrouillage LUKS2 pour le démarrage sur Instantané 1 (attente 45 s comme test-iso.yml)
sleep 45
for essai in 1 2 3; do
  grep -aq LYNX_SNAPSHOT_BOOT_OK "$log" && break
  kill -0 "$QPID" 2>/dev/null || break
  k l y n x t e s t ret || true
  for _ in $(seq 1 15); do
    grep -aq LYNX_SNAPSHOT_BOOT_OK "$log" && break
    kill -0 "$QPID" 2>/dev/null || break
    sleep 2
  done
done
grep -aq LYNX_SNAPSHOT_BOOT_OK "$log" || { echo "Échec boot instantané LUKS2"; cat "$log"; exit 1; }

# 2. Après linxos-instantane restaurer 1 + reboot, déverrouillage LUKS2 du système restauré (/@)
sleep 45
for essai in 1 2 3; do
  grep -aq LYNX_RESTAURATION_OK "$log" && break
  kill -0 "$QPID" 2>/dev/null || break
  k l y n x t e s t ret || true
  for _ in $(seq 1 30); do
    grep -aq LYNX_RESTAURATION_OK "$log" && break
    kill -0 "$QPID" 2>/dev/null || break
    sleep 2
  done
done
for _ in $(seq 1 15); do
  kill -0 "$QPID" 2>/dev/null || break
  sleep 1
done
if kill -0 "$QPID" 2>/dev/null; then
  echo quit | socat - "UNIX-CONNECT:$sock" >/dev/null 2>&1 || true
  sleep 2
  kill "$QPID" 2>/dev/null || true
fi
wait "$QPID" 2>/dev/null || true
cat "$log"
grep -aq LYNX_SNAPSHOT_BOOT_OK "$log"
grep -aq LYNX_GRUB_REFAIT_OK "$log"
grep -aq LYNX_RESTAURATION_OK "$log"
rm -f "$sock" "$image"
rmdir "$top" "$bootd" "$dir"
trap - EXIT
