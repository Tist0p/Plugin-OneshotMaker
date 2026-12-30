#!/usr/bin/env bash
set -euo pipefail

# OneShot Forge - Commercial pluginval strictness level 5+ validation runner
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BUILD_DIR="${1:-$SCRIPT_DIR/build}"
STRICTNESS="${PLUGINVAL_STRICTNESS:-5}"

VST3_PATH="${2:-}"
if [[ -z "$VST3_PATH" ]]; then
    VST3_PATH="$(find "$BUILD_DIR" -maxdepth 5 -name '*.vst3' -type d 2>/dev/null | head -n 1 || true)"
fi

if [[ -z "$VST3_PATH" || ! -d "$VST3_PATH" ]]; then
    echo "[ERR] Aucun bundle .vst3 trouve dans: $BUILD_DIR"
    echo "      Compilez d'abord le plugin via ./compile.sh ou passez le chemin .vst3 en argument."
    exit 1
fi

PLUGINVAL_BIN="${PLUGINVAL_BIN:-$(command -v pluginval || true)}"
if [[ -z "$PLUGINVAL_BIN" ]]; then
    echo "[INFO] pluginval introuvable dans PATH."
    echo "       Installation: https://github.com/Tracktion/pluginval/releases"
    echo "       Puis relancez: $0 \"$BUILD_DIR\" \"$VST3_PATH\""
    exit 0
fi

echo "[OneShot Forge] Validation pluginval (strictness=$STRICTNESS) : $VST3_PATH"
"$PLUGINVAL_BIN" \
    --strictness-level "$STRICTNESS" \
    --validate-in-process \
    --repeat 1 \
    --timeout-ms 60000 \
    --verbose \
    "$VST3_PATH"

echo "[OK] pluginval niveau $STRICTNESS valide sans erreur."
