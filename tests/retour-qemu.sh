#!/usr/bin/env bash
# Uniquement dans le runner GitHub, après les démarrages en mode snapshot.
set -euo pipefail
[[ ${GITHUB_ACTIONS:-} == true && -f gui.img && ! -L gui.img ]]
dir=$(mktemp -d)
image="$dir/retour.img"
cp --reflink=auto --sparse=always gui.img "$image"
boucle=$(sudo losetup -fP --show "$image")
top="$dir/top"
mkdir "$top"
fermer() {
  if mountpoint -q "$top"; then sudo umount "$top"; fi
  sudo losetup -d "$boucle"
}
trap fermer EXIT
sudo mount -t btrfs -o subvolid=5 "${boucle}p3" "$top"
cfg="$top/@/boot/grub/grub.cfg"
origine="$top/@instantanes/1"
sudo test -x "$origine/usr/bin/linxos-docteur"
sudo test -s "$origine/boot/grub/grub.cfg"
# Choisir l'entrée existante par son titre, sans recréer de commande linux.
menu=$(sudo awk -F"'" '/^submenu .Instantanés de Lynx OS/{print $2;exit}' "$cfg")
item=$(sudo awk -F"'" '/menuentry .Instantané 1 :/{print $2;exit}' "$cfg")
[[ -n $menu && -n $item ]]
printf "\nset default='%s>%s'\nset timeout=1\n" "$menu" "$item" | sudo tee -a "$cfg"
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
log=captures/retour.log
timeout 300 qemu-system-x86_64 "${opts[@]}" -m 2048 -smp 2 -vga std \
  -drive "file=$image,format=raw,if=virtio" -nic none -serial "file:$log" -display none -monitor none || {
  tail -50 "$log"; exit 1;
}
cat "$log"
grep -q LYNX_SNAPSHOT_BOOT_OK "$log"
grep -q LYNX_GRUB_REFAIT_OK "$log"
grep -q LYNX_RESTAURATION_OK "$log"
rm -f "$image"
rmdir "$top" "$dir"
