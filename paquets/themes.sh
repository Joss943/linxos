#!/usr/bin/env bash
# Installe les thèmes des interfaces LinX dans la racine du paquet linxos-interfaces.
# Usage : paquets/themes.sh RACINE   (git, sassc et libglib2.0-dev-bin nécessaires)
# Seules les variantes utilisées sont gardées : le paquet reste léger.
set -euo pipefail
D=$1
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
THEMES="$D/usr/share/themes" ICONES="$D/usr/share/icons"
mkdir -p "$THEMES" "$ICONES"
cloner() { git clone -q --depth 1 "https://github.com/$1.git" "$T/$2"; }

# --- Expert : Orchis (fenêtres) + Conflux (icônes), Colloid en secours ---
cloner vinceliuice/Orchis-theme orchis
"$T/orchis/install.sh" -d "$THEMES" -c dark -s standard </dev/null
cloner vinceliuice/Colloid-icon-theme colloid
"$T/colloid/install.sh" -d "$ICONES" </dev/null
cloner MoshiurRahmanAdib/Conflux-Icon-Theme conflux
rm -rf "$T"/conflux/{.git,.github,Workspace,images,preview.png,update.sh}
cp -a "$T/conflux" "$ICONES/Conflux"
sed -i 's/^Inherits=.*/Inherits=Colloid-Dark,Adwaita,hicolor/' "$ICONES/Conflux/index.theme"
# apps/scalable y est déclaré « Fixed 512 px » : rofi l'ignorerait (vue Activités)
sed -i '/^\[apps\/scalable\]/,/^$/s/^Type=Fixed/Type=Scalable\nMinSize=16\nMaxSize=512/' "$ICONES/Conflux/index.theme"

# --- Windows 11 : Fluent (coins arrondis) + icônes Fluent ---
cloner vinceliuice/Fluent-gtk-theme fluent
"$T/fluent/install.sh" -d "$THEMES" -c light -c dark -s standard --tweaks round </dev/null
cloner vinceliuice/Fluent-icon-theme fluent-icones
"$T/fluent-icones/install.sh" -d "$ICONES" standard </dev/null

# --- macOS Tahoe : MacTahoe (opaque, plus léger que la version transparente) ---
cloner vinceliuice/MacTahoe-gtk-theme mactahoe
# --silent-mode : pas d'animation ni de question (sinon échec sans terminal, comme en CI)
TERM=${TERM:-xterm} "$T/mactahoe/install.sh" --silent-mode -d "$THEMES" -c light -c dark -o solid </dev/null   || { cat /tmp/MacTahoe.lock/error_log.txt 2>/dev/null; exit 1; }
cloner vinceliuice/MacTahoe-icon-theme mactahoe-icones
"$T/mactahoe-icones/install.sh" -d "$ICONES" </dev/null

# Allègement : pas de thèmes GNOME Shell / Cinnamon / Plank inutiles ici,
# ni de caches (recréés par postinst)
find "$THEMES" -mindepth 2 -maxdepth 2 -type d \
  \( -name gnome-shell -o -name cinnamon -o -name plank -o -name unity -o -name metacity-1 \) \
  -exec rm -rf {} + 2>/dev/null || true
find "$ICONES" -name icon-theme.cache -delete
# Les thèmes doivent être lisibles par tous
chmod -R u+rwX,go+rX,go-w "$THEMES" "$ICONES"
echo "Thèmes : $(ls "$THEMES" | tr '\n' ' ')"
echo "Icônes : $(ls "$ICONES" | tr '\n' ' ')"
du -sh "$THEMES" "$ICONES"
