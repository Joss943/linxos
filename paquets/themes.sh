#!/usr/bin/env bash
# Installe les thèmes des interfaces Lynx dans la racine du paquet linxos-interfaces.
# Usage : paquets/themes.sh RACINE   (git, sassc et libglib2.0-dev-bin nécessaires)
# Seules les variantes utilisées sont gardées : le paquet reste léger.
set -euo pipefail
D=$1
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
THEMES="$D/usr/share/themes" ICONES="$D/usr/share/icons"
mkdir -p "$THEMES" "$ICONES"
cloner() { echo ">> $1"; git clone -q --depth 1 "https://github.com/$1.git" "$T/$2"; }
# Lance un installeur de thème ; en cas d'échec, affiche son code pour le diagnostic
installer() { local nom=$1; shift; "$@" </dev/null || { echo "ÉCHEC de l'installation de $nom (code $?)"; exit 1; }; }

# --- Expert : Orchis (fenêtres) + Conflux (icônes), Colloid en secours ---
cloner vinceliuice/Orchis-theme orchis
installer Orchis "$T/orchis/install.sh" -d "$THEMES" -c dark -s standard
cloner vinceliuice/Colloid-icon-theme colloid
installer Colloid "$T/colloid/install.sh" -d "$ICONES"
cloner MoshiurRahmanAdib/Conflux-Icon-Theme conflux
rm -rf "$T"/conflux/{.git,.github,Workspace,images,preview.png,update.sh}
cp -a "$T/conflux" "$ICONES/Conflux"
sed -i 's/^Inherits=.*/Inherits=Colloid-Dark,Adwaita,hicolor/' "$ICONES/Conflux/index.theme"
# apps/scalable y est déclaré « Fixed 512 px » : rofi l'ignorerait (vue Activités)
sed -i '/^\[apps\/scalable\]/,/^$/s/^Type=Fixed/Type=Scalable\nMinSize=16\nMaxSize=512/' "$ICONES/Conflux/index.theme"
# Icônes de l'interface Expert : Sevi (CC BY-SA 4.0), variantes claire et sombre.
# Il hérite de Papirus (plus de 100 Mo) : Colloid, déjà là, complète à la place.
cloner TaylanTatli/Sevi sevi
installer Sevi bash "$T/sevi/install.sh" -d "$ICONES"
[ -f "$ICONES/Sevi-dark/index.theme" ] || { echo "Sevi-dark absent"; exit 1; }
sed -i 's/^Inherits=.*/Inherits=Colloid,Adwaita,hicolor/' "$ICONES/Sevi/index.theme"
sed -i 's/^Inherits=.*/Inherits=Sevi,Colloid-Dark,Adwaita,hicolor/' "$ICONES/Sevi-dark/index.theme"

# --- Windows 11 : Fluent (coins arrondis) + icônes Fluent ---
cloner vinceliuice/Fluent-gtk-theme fluent
installer Fluent "$T/fluent/install.sh" -d "$THEMES" -c light -c dark -s standard --tweaks round
cloner vinceliuice/Fluent-icon-theme fluent-icones
installer "icônes Fluent" "$T/fluent-icones/install.sh" -d "$ICONES" standard

# --- macOS Tahoe : MacTahoe (opaque, plus léger que la version transparente) ---
# Icônes façon Windows 11 (dossiers jaunes, style Fluent)
cloner yeyushengfan258/Win11-icon-theme win11-icones
installer "icônes Win11" "$T/win11-icones/install.sh" -d "$ICONES"
cloner vinceliuice/MacTahoe-gtk-theme mactahoe
# Son script envoie ses erreurs dans un fichier qu'il efface en quittant : on les garde à l'écran
sed -i 's#exec 2> "${MACTAHOE_TMP_DIR}/error_log.txt"#:#' "$T/mactahoe/libs/lib-core.sh"
# En conteneur de compilation : ni utilisateur connecté, ni sudo ; on installe dans un dossier,
# donc ni l'un ni l'autre n'est utile (sans ces correctifs, le script quitte en silence)
sed -i -e 's#^MY_HOME=$(getent passwd "${MY_USERNAME}" | cut -d: -f6)#MY_HOME="${HOME:-/root}"#'        -e 's#^SUDO_BIN="$(command -v sudo)"#SUDO_BIN="$(command -v sudo || true)"#' "$T/mactahoe/libs/lib-core.sh"
sed -i 's#full_sudo "${1}"; silent_mode=#silent_mode=#' "$T/mactahoe/install.sh"
grep -q '^MY_HOME="${HOME' "$T/mactahoe/libs/lib-core.sh" || echo "Attention : correctif MacTahoe non appliqué"
# --silent-mode : ni animation ni question (sinon échec sans terminal) ; sans -c il installe clair et sombre
USER=${USER:-root} TERM=${TERM:-xterm} installer MacTahoe "$T/mactahoe/install.sh" --silent-mode -d "$THEMES" -o solid
cloner vinceliuice/MacTahoe-icon-theme mactahoe-icones
installer "icônes MacTahoe" "$T/mactahoe-icones/install.sh" -d "$ICONES"

# --- Curseurs façon Windows 11 (Fluent) et macOS (WhiteSur) : quelques centaines de Ko ---
# Facultatifs : sans eux, le curseur par défaut reste utilisé
[ -d "$T/fluent-icones/cursors/dist" ] && cp -a "$T/fluent-icones/cursors/dist" "$ICONES/Fluent-cursors" \
  || echo "Curseurs Windows absents"
if git clone -q --depth 1 https://github.com/vinceliuice/WhiteSur-cursors.git "$T/whitesur-curseurs" \
   && [ -d "$T/whitesur-curseurs/dist" ]; then
  cp -a "$T/whitesur-curseurs/dist" "$ICONES/WhiteSur-cursors"
else
  echo "Curseurs macOS absents"
fi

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
