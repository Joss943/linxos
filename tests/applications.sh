#!/bin/bash
set -euo pipefail
association() {
  local actuel
  # Lire toute la réponse. head fermait le tube avant la fin de gio (SIGPIPE).
  actuel=$(LC_ALL=C gio mime "$1" 2>&1) || { echo "$actuel"; exit 1; }
  echo "$actuel"
  [[ ${actuel%%$'\n'*} == *": $2.desktop" ]]
}
case "${1:-}" in
  lite) export XDG_CONFIG_DIRS="/etc/xdg/linxos-lite:${XDG_CONFIG_DIRS:-/etc/xdg}" ;;
  expert|windows|macos) ;;
  ouvrir)
    brave-origin-stable --version
    export XDG_RUNTIME_DIR=$(mktemp -d)
    for app in wordcraft gridcraft deckcraft; do
      "$app" >"captures/$app.log" 2>&1 &
      pid=$!
      ok=0
      for i in {1..35}; do
        sleep 1
        kill -0 "$pid" 2>/dev/null || break
        if xdotool search --onlyvisible --class "$app" >/dev/null; then
          sleep 3
          kill -0 "$pid" || break
          import -window root "captures/$app.png"
          ok=1
          break
        fi
      done
      kill "$pid" 2>/dev/null || true
      wait "$pid" || true
      if (( ! ok )); then tail -30 "captures/$app.log"; xwininfo -root -tree; exit 1; fi
    done
    exit 0 ;;
  *) exit 2 ;;
esac
association text/html brave-origin
association x-scheme-handler/http brave-origin
association x-scheme-handler/https brave-origin
association application/vnd.openxmlformats-officedocument.wordprocessingml.document ai.storyteller.wordcraft
association application/vnd.openxmlformats-officedocument.spreadsheetml.sheet ai.storyteller.gridcraft
association application/vnd.openxmlformats-officedocument.presentationml.presentation ai.storyteller.deckcraft
echo "$1 OK"
