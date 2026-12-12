#!/bin/bash
# Dittux – installation sur macOS en une commande.
#
#   ./unix/install-macos.command               compile, installe, démarre au login, ouvre l'app
#   ./unix/install-macos.command --no-autostart  idem, sans lancement automatique au démarrage
#   ./unix/install-macos.command --uninstall     désinstalle (l'historique est conservé)
#
# Double-cliquable depuis le Finder (extension .command → s'ouvre dans Terminal).
#
# Étapes : dépendances Homebrew → compilation Release → tests → embarquement de Qt
# (macdeployqt) → signature ad hoc → copie dans /Applications → LaunchAgent → ouverture.

set -euo pipefail

APP_NAME="Dittux"
BUNDLE_ID="fr.dittux.app"
DEST="/Applications/${APP_NAME}.app"
AGENT="${HOME}/Library/LaunchAgents/${BUNDLE_ID}.plist"
DATA_DIR="${HOME}/Library/Application Support/Dittux"

SRC_DIR="$(cd "$(dirname "$0")" && pwd)"   # unix/
BUILD_DIR="${SRC_DIR}/build-release"
STAGE_DIR="${BUILD_DIR}/stage"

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
die()  { printf '\033[1;31m✗ %s\033[0m\n' "$*" >&2; exit 1; }

[[ "$(uname -s)" == "Darwin" ]] || die "Ce script est réservé à macOS."

quit_running() {
    if pgrep -x "$APP_NAME" >/dev/null; then
        step "Fermeture de ${APP_NAME} en cours d'exécution"
        osascript -e "tell application id \"${BUNDLE_ID}\" to quit" >/dev/null 2>&1 || true
        for _ in {1..20}; do pgrep -x "$APP_NAME" >/dev/null || break; sleep 0.25; done
        pkill -x "$APP_NAME" 2>/dev/null || true
        sleep 0.5
        ok "Fermé"
    fi
}

remove_autostart() {
    if [[ -f "$AGENT" ]]; then
        launchctl bootout "gui/$(id -u)" "$AGENT" >/dev/null 2>&1 || true
        rm -f "$AGENT"
    fi
}

# ------------------------------------------------------------------ désinstallation
if (( UNINSTALL )); then
    quit_running
    step "Désinstallation"
    remove_autostart
    rm -rf "$DEST"
    ok "${APP_NAME} désinstallé. Historique conservé dans : ${DATA_DIR}"
    exit 0
fi

# ------------------------------------------------------------------ dépendances
step "Vérification des dépendances (Homebrew : cmake, ninja, qt)"
command -v brew >/dev/null || die "Homebrew est requis : https://brew.sh"
xcode-select -p >/dev/null 2>&1 || die "Outils de compilation absents : lance 'xcode-select --install'."
for formula in cmake ninja qt; do
    if ! brew list --formula "$formula" >/dev/null 2>&1; then
        echo "Installation de $formula…"
        brew install "$formula"
    fi
done
QT_PREFIX="$(brew --prefix qt)"
ok "Dépendances présentes (Qt : ${QT_PREFIX})"

# ------------------------------------------------------------------ compilation
step "Compilation (Release)"
cmake -S "$SRC_DIR" -B "$BUILD_DIR" -G Ninja \
      -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$QT_PREFIX" >/dev/null
cmake --build "$BUILD_DIR"
ok "Compilé"

step "Tests"
ctest --test-dir "$BUILD_DIR" --output-on-failure
ok "Tests OK"

# ------------------------------------------------------------------ embarquement + signature
# On travaille sur une copie : macdeployqt modifie le bundle et ne doit pas
# toucher celui que CMake recompile.
step "Embarquement de Qt dans l'app (macdeployqt)"
rm -rf "$STAGE_DIR"
mkdir -p "$STAGE_DIR"
cp -R "${BUILD_DIR}/${APP_NAME}.app" "$STAGE_DIR/"
STAGED_APP="${STAGE_DIR}/${APP_NAME}.app"
# macdeployqt est très bavard (et signale des erreurs « libsharpyuv » qui ne
# concernent que le plugin WebP, inutile à Dittux) : sortie dans un journal.
DEPLOY_LOG="${BUILD_DIR}/macdeployqt.log"
"${QT_PREFIX}/bin/macdeployqt" "$STAGED_APP" >"$DEPLOY_LOG" 2>&1 \
    || { cat "$DEPLOY_LOG"; die "macdeployqt a échoué (journal : ${DEPLOY_LOG})"; }
if otool -L "${STAGED_APP}/Contents/MacOS/${APP_NAME}" | grep -q "/opt/homebrew"; then
    die "L'app dépend encore de Homebrew après macdeployqt."
fi
ok "Qt embarqué ($(du -sh "$STAGED_APP" | cut -f1))"

step "Signature ad hoc"
codesign --force --deep -s - --identifier "$BUNDLE_ID" "$STAGED_APP"
codesign --verify --deep "$STAGED_APP"
ok "Signé"

# ------------------------------------------------------------------ installation
quit_running
step "Installation dans ${DEST}"
rm -rf "$DEST"
ditto "$STAGED_APP" "$DEST"
ok "Installé"

# ------------------------------------------------------------------ démarrage auto
if (( AUTOSTART )); then
    step "Lancement automatique à l'ouverture de session"
    mkdir -p "$(dirname "$AGENT")"
    remove_autostart
    cat > "$AGENT" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>Label</key>
    <string>${BUNDLE_ID}</string>
    <key>ProgramArguments</key>
    <array>
        <string>/usr/bin/open</string>
        <string>${DEST}</string>
    </array>
    <key>RunAtLoad</key>
    <true/>
</dict>
</plist>
EOF
    plutil -lint "$AGENT" >/dev/null
    ok "Dittux démarrera à chaque ouverture de session (${AGENT})"
else
    remove_autostart
fi

# ------------------------------------------------------------------ ouverture
step "Ouverture de ${APP_NAME}"
open "$DEST" --args --show
ok "Dittux tourne : icône dans la barre des menus, raccourci Cmd+\`"

cat <<'EOF'

Pour que Dittux colle directement dans l'app active :
  Réglages Système → Confidentialité et sécurité → Accessibilité → activer Dittux
  (macOS le propose au premier collage). Après une réinstallation, si le collage
  automatique ne marche plus : retire Dittux de cette liste (bouton −) puis rajoute-le,
  car chaque compilation change la signature de l'app.
EOF
