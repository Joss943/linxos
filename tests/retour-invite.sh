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
    sync
    systemctl reboot ;;
  /@)
    test -z "$(/usr/sbin/linxos-instantane actuel)"
    for i in {1..60}; do systemctl is-active --quiet lightdm && break; sleep 1; done
    systemctl is-active lightdm
    nft list chain inet linxos entree | grep 'policy drop'
    timeout 45 linxos-docteur >/run/diagnostic-ci
    test -s /run/diagnostic-ci
    echo LYNX_RESTAURATION_OK
    systemctl poweroff ;;
  *) false ;;
esac
