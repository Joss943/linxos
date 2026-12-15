#!/usr/bin/env bash
# Construit les paquets Lynx dans dist/.
# Usage : paquets/build-debs.sh [VERSION]   (à lancer dans Debian 13 :
#         cargo, rustc, dpkg-dev, librsvg2-bin, git, sassc, libglib2.0-dev-bin, gtk-update-icon-cache,
#         gcc, pkg-config, libgtk-3-dev, libx11-dev, libxext-dev et libxrandr-dev nécessaires)
set -euo pipefail
ROOT=$(cd "$(dirname "$(readlink -f "$0")")/.." && pwd)
VERSION=${1:-"$(cat "$ROOT/paquets/VERSION")~local"}
OUT="$ROOT/dist"; WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
rm -rf "$OUT"; mkdir -p "$OUT"

# Outils Rust (bibliothèque standard seulement, sans code non sûr)
cargo test --locked --offline --manifest-path "$ROOT/rust/linxos-diagnostic/Cargo.toml" --target-dir "$WORK/cargo"
for r in linxos-exe linxos-lanceur linxos-diagnostic; do
  CARGO_TARGET_DIR="$WORK/cargo" cargo build --offline --release --manifest-path "$ROOT/rust/$r/Cargo.toml"
done

# Le panneau Vulkan est compilé avec la chaîne Rust récente du conteneur.
CARGO_TARGET_DIR="$ROOT/rust/linxos-verre/target" cargo build --locked --release --manifest-path "$ROOT/rust/linxos-verre/Cargo.toml"

for pkg in linxos-base linxos-desktop linxos-tools linxos-interfaces linxos-expert; do
  d="$WORK/$pkg"
  cp -a "$ROOT/paquets/$pkg" "$d"
  case $pkg in
    linxos-desktop)
      for f in "$d"/usr/share/backgrounds/linxos/*.svg; do
        rsvg-convert -w 1920 -h 1080 "$f" -o "${f%.svg}.png"
      done
      install -Dm755 "$WORK/cargo/release/linxos-lanceur" "$d/usr/bin/linxos-lanceur"
      install -Dm755 "$WORK/cargo/release/linxos-calcul-mode" "$d/usr/libexec/linxos/linxos-calcul-mode"
      install -Dm755 "$ROOT/rust/linxos-verre/target/release/linxos-verre" "$d/usr/libexec/linxos/linxos-verre"
      # Gestionnaire des tâches / Moniteur d'activité : petit programme C (optimisé taille)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/bin/linxos-taches" \
        "$ROOT/paquets/sources/linxos-taches.c" $(pkg-config --cflags --libs gtk+-3.0 x11)
      # Visuels OpenGL de GTK préparés hors de la session (voir linxos-visuels.c)
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/libexec/linxos/visuels" \
        "$ROOT/paquets/sources/linxos-visuels.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Moniteur du fond d'écran : sans GTK ni Pango (Xlib + cairo seul), quelques Mo
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/bin/linxos-moniteur" \
        "$ROOT/paquets/sources/linxos-moniteur.c" $(pkg-config --cflags --libs cairo-xlib x11 xext) -lm
      # Ancrage des fenêtres (Win+flèches, Win+Z) : Xlib seule, se termine aussitôt
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/bin/linxos-ancrage" \
        "$ROOT/paquets/sources/linxos-ancrage.c" $(pkg-config --cflags --libs x11 xrandr)
      # Historique du presse-papiers opt-in (Xlib seule, < 1 Mo PSS, RAM tmpfs)
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-clipd" \
        "$ROOT/paquets/sources/linxos-clipd.c" $(pkg-config --cflags --libs x11)
      rsvg-convert -w 300 "$d/usr/share/linxos/logo-texte.svg" -o "$d/usr/share/linxos/logo-texte.png"
      rsvg-convert -w 128 -h 128 "$d/usr/share/icons/hicolor/scalable/apps/linxos-logo.svg" \
        -o "$d/usr/share/plymouth/themes/linxos/watermark.png" ;;
    linxos-base)
      install -Dm755 "$WORK/cargo/release/linxos-diagnostic" "$d/usr/libexec/linxos/linxos-diagnostic"
      mkdir -p "$d/usr/share/linxos"
      rsvg-convert -w 1024 -h 768 "$ROOT/config/bootloaders/splash.svg" -o "$d/usr/share/linxos/grub.png" ;;
    linxos-tools)
      install -Dm755 "$WORK/cargo/release/linxos-exe" "$d/usr/bin/linxos-exe" ;;
    linxos-interfaces)
      "$ROOT/paquets/themes.sh" "$d" ;;
  esac
  sed -i "s/@VERSION@/$VERSION/" "$d/DEBIAN/control"
  # Tout fichier sous /etc est un fichier de configuration (préservé s'il est modifié)
  ( cd "$d" && if [ -d etc ]; then find etc -type f | sed 's#^#/#' | sort; fi ) > "$d/DEBIAN/conffiles"
  [ -s "$d/DEBIAN/conffiles" ] || rm -f "$d/DEBIAN/conffiles"
  echo "Installed-Size: $(du -sk --exclude=DEBIAN "$d" | cut -f1)" >> "$d/DEBIAN/control"
  find "$d" -path "$d/DEBIAN" -prune -o -type d -exec chmod 755 {} +
  dpkg-deb --root-owner-group -Zxz --build "$d" "$OUT/"
done
ls -l "$OUT"
