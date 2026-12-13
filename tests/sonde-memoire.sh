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
      [ -n "$s" ] && echo "$s $n"
    done > /run/sonde.txt
    echo "--- programmes (PSS, Mo)"
    awk '{t[$2]+=$1} END{for(k in t) printf "%6d %s\n", t[k]/1024, k}' /run/sonde.txt | sort -rn | head -30
    awk '{T+=$1} END{printf "TOTAL programmes : %d Mo\n", T/1024}' /run/sonde.txt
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
{ echo "=== ECHECS"; systemctl --failed --no-pager 2>&1
  for u in $(systemctl --failed --no-legend --plain 2>/dev/null | awk '{print $1}'); do
    echo "--- $u : $(systemctl show -p Result,ExecMainStatus,ActiveEnterTimestamp "$u" 2>/dev/null | tr '\n' ' ')"
    journalctl -b -u "$u" -n 6 --no-pager -o cat 2>&1
  done
  echo "--- noyau (mémoire)"; dmesg 2>/dev/null | grep -iE "oom|out of memory|killed process|page allocation" | tail -10
  echo "--- zram au démarrage"; journalctl -b -u systemd-zram-setup@zram0 -o short-monotonic --no-pager 2>&1 | tail -3
  echo "=== FIN"; } > /dev/ttyS0 2>&1
