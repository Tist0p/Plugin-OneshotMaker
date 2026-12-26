#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PLUGIN_DIR="${ROOT_DIR}/plugin-vst3"
BUILD_DIR="${1:-${PLUGIN_DIR}/build-onnx}"
DIST_ROOT="${ROOT_DIR}/dist"
STAGE_DIR="${DIST_ROOT}/OneShotForge-linux-x64"
VERSION="${ONESHOTFORGE_VERSION:-3.1.0}"
JOBS="${BUILD_JOBS:-$(nproc 2>/dev/null || echo 4)}"
ARCHIVE_PATH="${DIST_ROOT}/OneShotForge-v${VERSION}-linux-x64.tar.gz"

echo "[release-linux] Packaging OneShot Forge v${VERSION} (${JOBS} threads, build=${BUILD_DIR})..."

# Auto-detection ONNX Runtime (meme logique que compile.sh)
if [[ -z "${ONNXRUNTIME_ROOT:-}" ]]; then
  for candidate in \
    "${HOME}"/onnxruntime/onnxruntime-linux-x64-* \
    "${HOME}"/onnxruntime \
    /opt/onnxruntime \
    /usr/local/onnxruntime; do
    if [[ -d "${candidate}/include" && -d "${candidate}/lib" ]]; then
      ONNXRUNTIME_ROOT="${candidate}"
      break
    fi
  done
fi

# 1. Configure (if needed) & build Release
if [[ ! -f "${BUILD_DIR}/CMakeCache.txt" ]]; then
  CMAKE_ARGS=(-S "${PLUGIN_DIR}" -B "${BUILD_DIR}" -DCMAKE_BUILD_TYPE=Release)
  if [[ -n "${ONNXRUNTIME_ROOT:-}" ]]; then
    echo "[release-linux] ONNX Runtime detecte : ${ONNXRUNTIME_ROOT}"
    CMAKE_ARGS+=(-DONNXRUNTIME_ROOT="${ONNXRUNTIME_ROOT}")
  fi
  cmake "${CMAKE_ARGS[@]}"
fi
cmake --build "${BUILD_DIR}" --config Release -j "${JOBS}"

# 2. Run C++ DSP & regression tests
echo "[release-linux] Execution des tests unitaires CTest..."
ctest --test-dir "${BUILD_DIR}" --output-on-failure

# 3. Optional pluginval validation
if command -v pluginval >/dev/null 2>&1; then
  "${ROOT_DIR}/scripts/run_pluginval.sh" "${BUILD_DIR}"
else
  echo "[release-linux] pluginval absent — etape ignoree (installez-le pour niveau 5)."
fi

# 4. Stage release payload
rm -rf "${STAGE_DIR}"
mkdir -p "${STAGE_DIR}/models"

VST3_SRC="${BUILD_DIR}/OneShotForge_artefacts/Release/VST3/OneShot Forge.vst3"
STANDALONE_SRC="${BUILD_DIR}/OneShotForge_artefacts/Release/Standalone/OneShot Forge"

if [[ -d "${VST3_SRC}" ]]; then
  cp -a "${VST3_SRC}" "${STAGE_DIR}/"
else
  echo "[release-linux] Erreur : bundle VST3 introuvable (${VST3_SRC})." >&2
  exit 1
fi

if [[ -f "${STANDALONE_SRC}" ]]; then
  cp -a "${STANDALONE_SRC}" "${STAGE_DIR}/"
fi

# Copy bundled ONNX / metadata files if present
if [[ -d "${ROOT_DIR}/model/exports" ]]; then
  cp -a "${ROOT_DIR}/model/exports/." "${STAGE_DIR}/models/" 2>/dev/null || true
fi

# 5. Generate local user installer inside archive
cat > "${STAGE_DIR}/install.sh" <<'EOF'
#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VST3_DEST="${HOME}/.vst3"
BIN_DEST="${HOME}/.local/bin"
MODEL_DEST="${HOME}/Documents/OneShotForge/models"

mkdir -p "${VST3_DEST}" "${BIN_DEST}" "${MODEL_DEST}"

if [[ -d "${SCRIPT_DIR}/OneShot Forge.vst3" ]]; then
  rm -rf "${VST3_DEST}/OneShot Forge.vst3"
  cp -a "${SCRIPT_DIR}/OneShot Forge.vst3" "${VST3_DEST}/"
  echo "[install] VST3 installe dans : ${VST3_DEST}/OneShot Forge.vst3"
fi

if [[ -f "${SCRIPT_DIR}/OneShot Forge" ]]; then
  cp -a "${SCRIPT_DIR}/OneShot Forge" "${BIN_DEST}/oneshot-forge"
  chmod +x "${BIN_DEST}/oneshot-forge"
  echo "[install] Standalone installe dans : ${BIN_DEST}/oneshot-forge"
fi

if [[ -d "${SCRIPT_DIR}/models" ]] && [[ -n "$(ls -A "${SCRIPT_DIR}/models" 2>/dev/null)" ]]; then
  cp -a "${SCRIPT_DIR}/models/." "${MODEL_DEST}/"
  echo "[install] Modeles copies dans : ${MODEL_DEST}"
fi

echo "[install] Termine. Rescannez les plugins VST3 dans FL Studio / DAW."
EOF
chmod +x "${STAGE_DIR}/install.sh"

# 6. Create tarball
mkdir -p "${DIST_ROOT}"
tar -C "${DIST_ROOT}" -czf "${ARCHIVE_PATH}" "$(basename "${STAGE_DIR}")"
echo "[release-linux] Archive prete : ${ARCHIVE_PATH}"
echo "[release-linux] Installation locale : tar -xzf ${ARCHIVE_PATH} && ./OneShotForge-linux-x64/install.sh"
