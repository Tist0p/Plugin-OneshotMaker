#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
VST3_DIR="${ROOT_DIR}/plugin-vst3"
STRICTNESS="${PLUGINVAL_STRICTNESS:-5}"

DEFAULT_BUILD_DIR="${VST3_DIR}/build"
BUILD_DIR="${1:-${DEFAULT_BUILD_DIR}}"

# Locate compiled OneShot Forge VST3 bundle
VST3_BUNDLE=""
for candidate in \
  "${BUILD_DIR}/OneShotForge_artefacts/Release/VST3/OneShot Forge.vst3" \
  "${BUILD_DIR}/OneShotForge_artefacts/Debug/VST3/OneShot Forge.vst3" \
  "${BUILD_DIR}/OneShotForge_artefacts/VST3/OneShot Forge.vst3" \
  "${HOME}/.vst3/OneShot Forge.vst3" \
  "${ROOT_DIR}/dist/linux/OneShot Forge.vst3"; do
  if [[ -d "${candidate}" ]]; then
    VST3_BUNDLE="${candidate}"
    break
  fi
done

if [[ -z "${VST3_BUNDLE}" ]]; then
  echo "[pluginval] Aucun bundle 'OneShot Forge.vst3' trouve dans ${BUILD_DIR} ni ~/.vst3."
  echo "[pluginval] Compilez d'abord le plugin : ./compile.sh"
  exit 1
fi

echo "[pluginval] Bundle cible : ${VST3_BUNDLE}"

if ! command -v pluginval >/dev/null 2>&1; then
  cat <<'EOF'
[pluginval] L'utilitaire 'pluginval' n'est pas installe dans votre PATH.
Installation Linux rapide :
  mkdir -p ~/.local/bin && cd /tmp
  curl -fsSL -o pluginval.zip https://github.com/Tracktion/pluginval/releases/latest/download/pluginval_Linux.zip
  unzip -o pluginval.zip && chmod +x pluginval && mv pluginval ~/.local/bin/
Puis relancez :
  ./scripts/run_pluginval.sh
EOF
  exit 0
fi

echo "[pluginval] Validation en cours (strictness=${STRICTNESS})..."
pluginval \
  --strictness-level "${STRICTNESS}" \
  --validate-in-process \
  --timeout-ms 60000 \
  --skip-gui-tests \
  "${VST3_BUNDLE}"

echo "[pluginval] Succes : ${VST3_BUNDLE} valide au niveau ${STRICTNESS}."
