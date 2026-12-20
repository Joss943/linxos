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

# Même révision des icônes dans les aperçus et sur l’ISO.
icones_source() {
  local repo=$1 dir="$T/$2" ref=$3
  git init -q "$dir"
  git -C "$dir" fetch -q --depth=1 "https://github.com/$repo.git" "$ref"
  git -C "$dir" checkout -q --detach FETCH_HEAD
  test "$(git -C "$dir" rev-parse HEAD)" = "$ref"
  echo "Icônes $repo $ref"
}

# --- Expert : Orchis et Qogir sombre. Lite : Conflux et Colloid ---
cloner vinceliuice/Orchis-theme orchis
installer Orchis "$T/orchis/install.sh" -d "$THEMES" -c dark -s standard
icones_source vinceliuice/Qogir-icon-theme qogir c633057ba0d27a504b3255144071c9691ed0264a
# L’installateur amont associe -c dark à Light. Construire les variantes
# dans un répertoire privé et ne garder que la base et la variante sombre.
# Le nettoyage amont et les curseurs restent hors du système de construction.
mkdir -p "$T/qogir-sortie"
sed -i -e '/^make_cursors_svg$/,$d' "$T/qogir/install.sh"
cat >> "$T/qogir/install.sh" <<'QOGIR'
install "$dest" Qogir "" ""
install "$dest" Qogir "" "-Dark"
QOGIR
installer Qogir bash "$T/qogir/install.sh" -d "$T/qogir-sortie"
for nom in Qogir Qogir-Dark; do
  cp -a "$T/qogir-sortie/$nom" "$ICONES/"
  rm -rf "$ICONES/$nom/cursors" "$ICONES/$nom/cursor.theme"
done
test -s "$ICONES/Qogir-Dark/scalable/apps/utilities-terminal.svg"
cloner vinceliuice/Colloid-icon-theme colloid
installer Colloid "$T/colloid/install.sh" -d "$ICONES"
# Seul Colloid-Dark (et sa base Colloid) sert de repli à Conflux (Lite) : Colloid-Light est inutilisé
rm -rf "$ICONES/Colloid-Light"
cloner MoshiurRahmanAdib/Conflux-Icon-Theme conflux
rm -rf "$T"/conflux/{.git,.github,Workspace,images,preview.png,update.sh}
# Conflux ne sert qu'à Lite (écrans 1x) et possède déjà scalable/ : retirer les doublons 512 px et @2x
rm -rf "$T"/conflux/apps/512 "$T"/conflux/*@2x
sed -i -E '/^Directories=/s#[^,=]+@2x[^,]*,##g; /^Directories=/s#,?[^,=]+@2x[^,]*##g; /^Directories=/s#apps/512,##g; /^Directories=/s#,apps/512##g' "$T/conflux/index.theme"
cp -a "$T/conflux" "$ICONES/Conflux"
sed -i 's/^Inherits=.*/Inherits=Colloid-Dark,Adwaita,hicolor/' "$ICONES/Conflux/index.theme"
# apps/scalable y est déclaré « Fixed 512 px » : rofi l'ignorerait (vue Activités)
sed -i '/^\[apps\/scalable\]/,/^$/s/^Type=Fixed/Type=Scalable\nMinSize=16\nMaxSize=512/' "$ICONES/Conflux/index.theme"
# --- Windows 11 : Fluent (thème fenêtres + curseurs) et We10X (icônes) ---
cloner vinceliuice/Fluent-gtk-theme fluent
installer Fluent "$T/fluent/install.sh" -d "$THEMES" -c light -c dark -s standard --tweaks round
cloner vinceliuice/Fluent-icon-theme fluent-icones

icones_source yeyushengfan258/We10X-icon-theme we10x 0f52ff2dce554146f8f76ab2c7a5968fd773400d
installer We10X bash "$T/we10x/install.sh" -d "$ICONES"
# Le script amont crée ici un lien absolu vers le répertoire temporaire.
ln -sfn 32 "$ICONES/We10X/preferences/22"
test -s "$ICONES/We10X-dark/places/scalable/folder.svg"
# Pré-rendre les icônes de Corbeille du bureau Windows en PNG 48x48 (visuel strictement identique,
# évite à xfdesktop de charger librsvg-2.so + ~5 Mo de tas pour une seule icône SVG).
for t in We10X We10X-dark; do
  mkdir -p "$ICONES/$t/places/48"
  for ic in user-trash user-trash-full; do
    src="$ICONES/$t/places/scalable/$ic.svg"
    [ -e "$src" ] || src="$ICONES/We10X/places/scalable/$ic.svg"
    [ -e "$src" ] && rsvg-convert -w 48 -h 48 "$src" -o "$ICONES/$t/places/48/$ic.png"
  done
  if ! grep -q '^\[places/48\]' "$ICONES/$t/index.theme"; then
    sed -i 's/^Directories=/Directories=places\/48,/' "$ICONES/$t/index.theme"
    printf '\n[places/48]\nContext=Places\nSize=48\nType=Fixed\n' >> "$ICONES/$t/index.theme"
  fi
  test -s "$ICONES/$t/places/48/user-trash.png"
done

# --- macOS Tahoe : MacTahoe (opaque, plus léger que la version transparente) ---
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
icones_source vinceliuice/MacTahoe-icon-theme mactahoe-icones 839848b9a8a38a92a6936e30c4abe35cc6f2546d
installer "icônes MacTahoe" "$T/mactahoe-icones/install.sh" -d "$ICONES"

for nom in Qogir Qogir-Dark We10X We10X-dark MacTahoe MacTahoe-dark; do
  test -s "$ICONES/$nom/index.theme" && test -s "$ICONES/$nom/COPYING" || {
    echo "Thème ou licence manquante : $nom"; exit 1
  }
done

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
  \( -name gnome-shell -o -name cinnamon -o -name plank -o -name unity -o -name metacity-1 -o -name xfce-notify-4.0 -o -name openbox-3 \) \
  -exec rm -rf {} + 2>/dev/null || true
find "$ICONES" -name icon-theme.cache -delete
# Les thèmes doivent être lisibles par tous
chmod -R u+rwX,go+rX,go-w "$THEMES" "$ICONES"
echo "Thèmes : $(ls "$THEMES" | tr '\n' ' ')"
echo "Icônes : $(ls "$ICONES" | tr '\n' ' ')"
du -sh "$THEMES" "$ICONES"
