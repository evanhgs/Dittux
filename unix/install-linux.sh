#!/bin/bash
# Dittux – installation sur Linux (Ubuntu / Debian, GNOME Wayland ou X11) en une commande.
#
#   ./unix/install-linux.sh                 compile, installe, démarre au login, ouvre l'app
#   ./unix/install-linux.sh --no-autostart  idem, sans lancement automatique au démarrage
#   ./unix/install-linux.sh --uninstall     désinstalle (l'historique est conservé)
#
# Étapes : dépendances apt → compilation Release → tests → copie dans ~/.local
# (binaire, icône, lanceur) → lancement automatique → ouverture. Au démarrage,
# Dittux enregistre lui-même son raccourci global (Ctrl+ù par défaut) comme
# raccourci personnalisé GNOME qui exécute « dittux --show ».

set -euo pipefail

APP_NAME="Dittux"
APP_ID="fr.dittux.app"
BIN_NAME="dittux"

PREFIX="${HOME}/.local"
BIN_DEST="${PREFIX}/bin/${BIN_NAME}"
DESKTOP_FILE="${PREFIX}/share/applications/${APP_ID}.desktop"
ICON_FILE="${PREFIX}/share/icons/hicolor/256x256/apps/${APP_ID}.png"
AUTOSTART_FILE="${XDG_CONFIG_HOME:-${HOME}/.config}/autostart/${APP_ID}.desktop"
DATA_DIR="${XDG_DATA_HOME:-${HOME}/.local/share}/Dittux"

MEDIA_KEYS="org.gnome.settings-daemon.plugins.media-keys"
CUSTOM_PATH="/org/gnome/settings-daemon/plugins/media-keys/custom-keybindings/dittux/"

SRC_DIR="$(cd "$(dirname "$0")" && pwd)"   # unix/
BUILD_DIR="${SRC_DIR}/build-release"

AUTOSTART=1
UNINSTALL=0
for arg in "$@"; do
    case "$arg" in
        --no-autostart) AUTOSTART=0 ;;
        --uninstall)    UNINSTALL=1 ;;
        -h|--help)      sed -n '2,11p' "$0"; exit 0 ;;
        *) echo "Option inconnue : $arg (voir --help)" >&2; exit 2 ;;
    esac
done

step() { printf '\n\033[1;34m==> %s\033[0m\n' "$*"; }
ok()   { printf '\033[1;32m✓ %s\033[0m\n' "$*"; }
warn() { printf '\033[1;33m! %s\033[0m\n' "$*"; }
die()  { printf '\033[1;31m✗ %s\033[0m\n' "$*" >&2; exit 1; }

[[ "$(uname -s)" == "Linux" ]] || die "Ce script est réservé à Linux."

quit_running() {
    if pgrep -x -u "$(id -u)" "$BIN_NAME" >/dev/null; then
        step "Fermeture de ${APP_NAME} en cours d'exécution"
        pkill -x -u "$(id -u)" "$BIN_NAME" || true
        for _ in {1..20}; do pgrep -x -u "$(id -u)" "$BIN_NAME" >/dev/null || break; sleep 0.25; done
        pkill -9 -x -u "$(id -u)" "$BIN_NAME" 2>/dev/null || true
        ok "Fermé"
    fi
}

has_gnome_shortcuts() {
    command -v gsettings >/dev/null && gsettings list-schemas 2>/dev/null | grep -qx "$MEDIA_KEYS"
}

remove_gnome_shortcut() {
    has_gnome_shortcuts || return 0
    local list
    list="$(gsettings get "$MEDIA_KEYS" custom-keybindings)"
    if [[ "$list" == *"'${CUSTOM_PATH}'"* ]]; then
        list="$(python3 -c '
import ast, sys
paths = ast.literal_eval(sys.argv[1].removeprefix("@as "))
print(repr([p for p in paths if p != sys.argv[2]]))' "$list" "$CUSTOM_PATH")"
        gsettings set "$MEDIA_KEYS" custom-keybindings "$list"
    fi
    gsettings reset-recursively "${MEDIA_KEYS}.custom-keybinding:${CUSTOM_PATH}" 2>/dev/null || true
}

# ------------------------------------------------------------------ désinstallation
if (( UNINSTALL )); then
    quit_running
    step "Désinstallation"
    remove_gnome_shortcut
    rm -f "$BIN_DEST" "$DESKTOP_FILE" "$ICON_FILE" "$AUTOSTART_FILE"
    command -v update-desktop-database >/dev/null && update-desktop-database -q "${PREFIX}/share/applications" || true
    ok "${APP_NAME} désinstallé. Historique conservé dans : ${DATA_DIR}"
    exit 0
fi

# ------------------------------------------------------------------ dépendances
# wl-clipboard : surveillance du presse-papiers sous Wayland ;
# qt6-wayland : plugin Qt natif Wayland (sinon Qt passe par XWayland).
PACKAGES=(cmake ninja-build g++ qt6-base-dev qt6-wayland libgl-dev wl-clipboard)
step "Vérification des dépendances (${PACKAGES[*]})"
command -v dpkg >/dev/null && command -v apt-get >/dev/null \
    || die "Ce script attend une distribution Debian / Ubuntu (apt). Voir unix/README.md pour compiler à la main."
MISSING=()
for pkg in "${PACKAGES[@]}"; do
    dpkg -s "$pkg" >/dev/null 2>&1 || MISSING+=("$pkg")
done
if (( ${#MISSING[@]} )); then
    echo "Installation de : ${MISSING[*]} (mot de passe administrateur demandé)"
    sudo apt-get update
    sudo apt-get install -y "${MISSING[@]}"
fi
ok "Dépendances présentes"

# ------------------------------------------------------------------ compilation
step "Compilation (Release)"
cmake -S "$SRC_DIR" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$BUILD_DIR"
ok "Compilé"

step "Tests"
QT_QPA_PLATFORM=offscreen ctest --test-dir "$BUILD_DIR" --output-on-failure
ok "Tests OK"

# ------------------------------------------------------------------ installation
quit_running
step "Installation dans ${PREFIX}"
install -Dm755 "${BUILD_DIR}/${BIN_NAME}" "$BIN_DEST"
install -Dm644 "${SRC_DIR}/resources/dittux.png" "$ICON_FILE"
mkdir -p "$(dirname "$DESKTOP_FILE")"
cat > "$DESKTOP_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=${APP_NAME}
GenericName=Clipboard manager
GenericName[fr]=Gestionnaire de presse-papiers
Comment=Clipboard history (Ditto for Linux)
Comment[fr]=Historique du presse-papiers (Ditto pour Linux)
Exec=${BIN_DEST} --show
Icon=${APP_ID}
Terminal=false
Categories=Utility;
Keywords=clipboard;paste;history;ditto;presse-papiers;
StartupNotify=false
SingleMainWindow=true
EOF
command -v update-desktop-database >/dev/null && update-desktop-database -q "$(dirname "$DESKTOP_FILE")" || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "${PREFIX}/share/icons/hicolor" 2>/dev/null || true
ok "Installé : ${BIN_DEST}"

case ":${PATH}:" in
    *":${PREFIX}/bin:"*) ;;
    *) warn "${PREFIX}/bin n'est pas dans le PATH : la commande « dittux » n'est pas disponible dans le terminal (le lanceur et le raccourci fonctionnent quand même)." ;;
esac

# ------------------------------------------------------------------ démarrage auto
if (( AUTOSTART )); then
    step "Lancement automatique à l'ouverture de session"
    mkdir -p "$(dirname "$AUTOSTART_FILE")"
    cat > "$AUTOSTART_FILE" <<EOF
[Desktop Entry]
Type=Application
Name=${APP_NAME}
Exec=${BIN_DEST} --background
Icon=${APP_ID}
Terminal=false
NoDisplay=true
X-GNOME-Autostart-enabled=true
EOF
    ok "Dittux démarrera à chaque ouverture de session (${AUTOSTART_FILE})"
else
    rm -f "$AUTOSTART_FILE"
fi

# ------------------------------------------------------------------ ouverture
step "Ouverture de ${APP_NAME}"
setsid "$BIN_DEST" --show >/dev/null 2>&1 < /dev/null &
disown || true
sleep 1
pgrep -x -u "$(id -u)" "$BIN_NAME" >/dev/null || die "Dittux ne s'est pas lancé (essaie « ${BIN_DEST} » dans un terminal pour voir l'erreur)."

if has_gnome_shortcuts; then
    BINDING="$(gsettings get "${MEDIA_KEYS}.custom-keybinding:${CUSTOM_PATH}" binding 2>/dev/null || true)"
    ok "Dittux tourne : icône dans la barre du haut, raccourci ${BINDING//\'/}"
else
    ok "Dittux tourne."
    warn "Bureau autre que GNOME : crée toi-même un raccourci clavier qui exécute « ${BIN_DEST} --show »."
fi

cat <<'EOF'

Sous Wayland, une application ne peut pas simuler Ctrl+V : choisir un clip (Entrée
ou double-clic) le place dans le presse-papiers, il reste à appuyer sur Ctrl+V.
Le raccourci se modifie via l'icône de Dittux → « Change hotkey… »
(ou Paramètres → Clavier → Raccourcis personnalisés).
EOF
