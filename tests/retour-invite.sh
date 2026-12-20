#!/bin/bash
set -euo pipefail
trap 'echo "Échec de la restauration ligne $LINENO"; systemctl poweroff' ERR
test "$(cat /home/temoin-ci)" = lynx-ci
test -x /usr/bin/linxos-docteur
test ! -e /usr/bin/linxos-docteur.casse
case "$(findmnt -no FSROOT /)" in
  /@instantanes/1)
    test "$(/usr/sbin/linxos-instantane actuel)" = 1
    echo LYNX_SNAPSHOT_BOOT_OK
    /usr/sbin/linxos-instantane restaurer 1
    # Sur /boot séparé (LUKS2), retirer le choix CI à usage unique avant redémarrage sur /@
    sed -i '/# LYNX_CI_ONCE/d' /boot/grub/grub.cfg 2>/dev/null || true
    sync
    systemctl reboot ;;
  /@)
    test -z "$(/usr/sbin/linxos-instantane actuel)"
    for i in {1..60}; do systemctl is-active --quiet lightdm && break; sleep 1; done
    systemctl is-active lightdm
    nft list chain inet linxos entree | grep 'policy drop'
    nft list chain inet linxos transfert | grep 'policy drop'
    nft list set inet linxos partage_local | grep 'timeout'
    timeout 45 linxos-docteur >/run/diagnostic-ci
    test -s /run/diagnostic-ci
    if test -x /usr/libexec/linxos/linxos-diagnostic; then
      LC_ALL=C linxos-docteur --etat | tee /run/etat-ci
      grep -Fx 'Default input drop = yes' /run/etat-ci
      grep -Fx 'Snapshot volume mounted = yes' /run/etat-ci
      /usr/local/sbin/diagnostic-ci
      brave-origin-stable --version
    fi
    # Vérifier AUD-01 : linxos-demarrage.service via systemd-run régénère grub.cfg et retire le marqueur
    for i in {1..45}; do [ ! -f /var/log/linxos/menu-a-refaire ] && break; sleep 1; done
    test ! -f /var/log/linxos/menu-a-refaire
    test -s /boot/grub/grub.cfg
    echo LYNX_GRUB_REFAIT_OK
    echo LYNX_RESTAURATION_OK
    systemctl poweroff ;;
  *) false ;;
esac
