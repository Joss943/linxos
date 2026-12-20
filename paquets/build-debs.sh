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
cargo test --offline --manifest-path "$ROOT/rust/linxos-lanceur/Cargo.toml" --target-dir "$WORK/cargo"
cargo test --offline --manifest-path "$ROOT/rust/linxos-exe/Cargo.toml" --target-dir "$WORK/cargo"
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
      # Fonds d'écran en RGB 24 bits opaque (sans canal alpha inutile : ~2 Mo gagnés dans xfdesktop et greeter)
      cat > "$WORK/png-rgb.c" <<'PNGRGB'
#include <gdk-pixbuf/gdk-pixbuf.h>
int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++) {
        GdkPixbuf *src = gdk_pixbuf_new_from_file(argv[i], NULL);
        if (!src) continue;
        if (gdk_pixbuf_get_has_alpha(src)) {
            int w = gdk_pixbuf_get_width(src), h = gdk_pixbuf_get_height(src);
            GdkPixbuf *dst = gdk_pixbuf_new(GDK_COLORSPACE_RGB, FALSE, 8, w, h);
            if (dst) {
                gdk_pixbuf_fill(dst, 0x0d1117ff);
                gdk_pixbuf_composite(src, dst, 0, 0, w, h, 0, 0, 1.0, 1.0, GDK_INTERP_NEAREST, 255);
                gdk_pixbuf_save(dst, argv[i], "png", NULL, "compression", "9", NULL);
                g_object_unref(dst);
            }
        }
        g_object_unref(src);
    }
    return 0;
}
PNGRGB
      gcc -Os -Wall -o "$WORK/png-rgb" "$WORK/png-rgb.c" $(pkg-config --cflags --libs gdk-pixbuf-2.0)
      "$WORK/png-rgb" "$d"/usr/share/backgrounds/linxos/*.png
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
      # Coins chauds opt-in (Hot Corners, Xlib seule, < 400 Ko PSS si activé, 0 Ko par défaut)
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-coins" \
        "$ROOT/paquets/sources/linxos-coins-chauds.c" $(pkg-config --cflags --libs x11)
      # Démon de notifications à la demande (GIO + Cairo/Xlib, sans GTK, 0 Mo au repos)
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-notifyd" \
        "$ROOT/paquets/sources/linxos-notifyd.c" $(pkg-config --cflags --libs gio-2.0 cairo-xlib x11 xext xrandr) -lm
      # Centre de réglages rapides Windows 11 natif (C + GTK3, curseurs volume/luminosité, 0 Mo au repos)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-rapide" \
        "$ROOT/paquets/sources/linxos-rapide-win.c" $(pkg-config --cflags --libs gtk+-3.0) -lm
      # Menu Démarrer Windows 11 natif (C + GTK3, recherche + calcul en direct, Récents locaux, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-menu" \
        "$ROOT/paquets/sources/linxos-menu-win.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Spotlight macOS Tahoe natif (C + GTK3, résultats groupés + panneau d'aperçu en direct, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-spot" \
        "$ROOT/paquets/sources/linxos-spot-mac.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Snap Layouts visuels Windows 11 & Assistant d'ancrage (C + GTK3, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-snap" \
        "$ROOT/paquets/sources/linxos-snap-win.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Vue des tâches Windows 11 & Mission Control macOS Tahoe natifs (C + GTK3, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-vue" \
        "$ROOT/paquets/sources/linxos-vue-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Launchpad / Applications macOS Tahoe & Vue Activités Expert natifs (C + GTK3, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-grille" \
        "$ROOT/paquets/sources/linxos-grille-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Aperçu rapide unifié sur les 4 interfaces (Quick Look C + GTK3, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-look" \
        "$ROOT/paquets/sources/linxos-apercu-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Palette de commandes Expert native (C + GTK3, catégories + calcul live, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-pal" \
        "$ROOT/paquets/sources/linxos-palette-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Presse-papiers & Émojis unifiés natifs (C + GTK3, épingles RAM + 120+ émojis/symboles, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-clip" \
        "$ROOT/paquets/sources/linxos-clip-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Menu rapide Win+X & Écran de sécurité Ctrl+Alt+Suppr Windows 11 natifs (C + GTK3, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-winx" \
        "$ROOT/paquets/sources/linxos-winx-ui.c" $(pkg-config --cflags --libs gtk+-3.0) -lm
      # Fenêtre « À propos de Lynx OS » native (C + GTK3, style macOS Tahoe / Fluent / Expert, zéro coin noir)
      gcc -Os -s -Wall -Wno-deprecated-declarations -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-apropos" \
        "$ROOT/paquets/sources/linxos-apropos-ui.c" $(pkg-config --cflags --libs gtk+-3.0)
      # Enveloppe d'arrêt rapide pour tumblerd (libc seule, libère la RAM après 20 s d'inactivité)
      gcc -Os -s -Wall -Wl,--as-needed -o "$d/usr/libexec/linxos/linxos-tumblerd" \
        "$ROOT/paquets/sources/linxos-tumblerd.c"
      # Pré-rendre linxos-logo en PNG 24x24 et 48x48 (évite la rastérisation SVG répétée dans le panneau)
      for sz in 24 48; do
        mkdir -p "$d/usr/share/icons/hicolor/${sz}x${sz}/apps"
        rsvg-convert -w "$sz" -h "$sz" "$d/usr/share/icons/hicolor/scalable/apps/linxos-logo.svg" \
          -o "$d/usr/share/icons/hicolor/${sz}x${sz}/apps/linxos-logo.png"
      done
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
