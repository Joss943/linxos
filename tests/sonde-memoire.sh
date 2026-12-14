#!/bin/sh
# Test QEMU seulement (jamais dans l'ISO) : consommation globale de la mémoire,
# écrite sur le port série, à l'écran de connexion puis dans la session ouverte.
mesure() {
  {
    echo "=== MESURE $1"
    free -m
    for p in /proc/[0-9]*; do
      n=$(cat "$p/comm" 2>/dev/null) || continue
      s=$(awk '/^Pss:/{print $2}' "$p/smaps_rollup" 2>/dev/null)
      [ -n "$s" ] || continue
      # Chaque groupe de services est distingué des sessions et du gestionnaire graphique.
      groupe=$(awk -F: '$1=="0"{print $3}' "$p/cgroup" 2>/dev/null)
      case "$groupe" in
        /system.slice/lightdm.service*|/system.slice/display-manager.service*|/user.slice/*) classe=session ;;
        /system.slice/*|/init.scope) classe=socle ;;
        *) classe=autre ;;
      esac
      echo "$s $n $classe"
    done > /run/sonde.txt
    echo "--- programmes (PSS, Mo)"
    awk '{t[$3]+=$1} END{for(k in t) printf "PSS_KIO %s %d\n", k,t[k]}' /run/sonde.txt
    awk '{t[$2]+=$1} END{for(k in t) printf "%6d %s\n", t[k]/1024, k}' /run/sonde.txt | sort -rn | head -30
    awk '{T+=$1} END{printf "TOTAL programmes : %d Mo\n", T/1024}' /run/sonde.txt
    if [ "$1" = "ecran de connexion" ]; then
      systemd-analyze time
      systemd-analyze critical-chain --no-pager
      systemd-analyze blame --no-pager | head -25
      zramctl
      findmnt -no FSTYPE,OPTIONS /
      cat /sys/kernel/mm/lru_gen/enabled
      systemctl list-units --type=service --state=running --no-legend --no-pager
    fi
    echo "=== FIN"
  } > /dev/ttyS0 2>&1
}
sleep 75
mesure "ecran de connexion"
until pgrep -x xfce4-panel >/dev/null || pgrep -x enlightenment >/dev/null; do sleep 5; done
sleep 45
mesure "session ouverte"
{ echo "=== EFFETS"; pgrep -a picom || echo "picom ne tourne pas"; for j in /home/*/.cache/linxos-picom.log; do echo "-- $j"; tail -8 "$j"; done; echo "=== FIN"; } > /dev/ttyS0 2>&1
{ echo "=== INSTANTANES"; findmnt -no FSTYPE,SOURCE /; /usr/sbin/linxos-instantane liste
  echo "--- création d'un instantané manuel"; /usr/sbin/linxos-instantane creer manuel; /usr/sbin/linxos-instantane liste
  echo "--- entrées du menu de démarrage : $(grep -c "menuentry 'Instantané" /boot/grub/grub.cfg)"
  echo "--- docteur"; /usr/bin/linxos-docteur 2>&1 | tail -45
  echo "--- DNS"; resolvectl status 2>&1 | head -8; getent hosts deb.debian.org
  echo "=== FIN"; } > /dev/ttyS0 2>&1
