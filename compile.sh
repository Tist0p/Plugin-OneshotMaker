#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PLUGIN_DIR="$ROOT_DIR/plugin-vst3"
BUILD_DIR="$PLUGIN_DIR/build-onnx"
JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

CLEAN_BUILD=0
BUILD_WEB=0
for arg in "$@"; do
  case "$arg" in
    --clean) CLEAN_BUILD=1 ;;
    --web|--all) BUILD_WEB=1 ;;
    -h|--help)
      echo "Usage: ./compile.sh [--clean] [--web|--all]"
      echo "  --clean  Reconfigure CMake depuis zero dans plugin-vst3/build-onnx"
      echo "  --web    Compile aussi le prototype web (npm run lint && npm run build)"
      exit 0
      ;;
  esac
done

# Auto-detection du SDK ONNX Runtime C++ si non fourni via ONNXRUNTIME_ROOT
if [[ -z "${ONNXRUNTIME_ROOT:-}" ]]; then
  for candidate in \
    "$HOME"/onnxruntime/onnxruntime-linux-x64-* \
    "$HOME"/onnxruntime \
    /opt/onnxruntime \
    /usr/local/onnxruntime; do
    if [[ -d "$candidate/include" && -d "$candidate/lib" ]]; then
      ONNXRUNTIME_ROOT="$candidate"
      break
    fi
  done
fi

if [[ "$CLEAN_BUILD" -eq 1 && -d "$BUILD_DIR" ]]; then
  echo "[OneShot Forge] Nettoyage de $BUILD_DIR..."
  rm -rf "$BUILD_DIR"
fi

if [[ ! -f "$BUILD_DIR/CMakeCache.txt" ]]; then
  echo "[OneShot Forge] Configuration CMake (Release)..."
  CMAKE_ARGS=(-S "$PLUGIN_DIR" -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE=Release)
  if [[ -n "${ONNXRUNTIME_ROOT:-}" ]]; then
    echo "[OneShot Forge] ONNX Runtime detecte : $ONNXRUNTIME_ROOT"
    CMAKE_ARGS+=(-DONNXRUNTIME_ROOT="$ONNXRUNTIME_ROOT")
  else
    echo "[OneShot Forge] Attention : ONNX Runtime non trouve, compilation en mode DSP seul."
  fi
  cmake "${CMAKE_ARGS[@]}"
fi

echo "[OneShot Forge] Compilation VST3 + Standalone + Tests ($JOBS threads)..."
cmake --build "$BUILD_DIR" -j"$JOBS"

echo "[OneShot Forge] Execution des tests unitaires CTest..."
ctest --test-dir "$BUILD_DIR" --output-on-failure

STANDALONE_BIN="$BUILD_DIR/OneShotForge_artefacts/Release/Standalone/OneShot Forge"
VST3_BUNDLE="$BUILD_DIR/OneShotForge_artefacts/Release/VST3/OneShot Forge.vst3"

if [[ -f "$STANDALONE_BIN" ]]; then
  chmod +x "$STANDALONE_BIN"
fi
if [[ -f "$ROOT_DIR/execute.sh" ]]; then
  chmod +x "$ROOT_DIR/execute.sh"
fi

if [[ "$BUILD_WEB" -eq 1 && -f "$ROOT_DIR/package.json" ]]; then
  echo "[OneShot Forge] Verification TypeScript & Build Web..."
  (cd "$ROOT_DIR" && npm run lint && npm run build)
fi

echo "[OneShot Forge] Compilation terminee avec succes !"
[[ -f "$STANDALONE_BIN" ]] && echo "  - Standalone : $STANDALONE_BIN"
[[ -d "$VST3_BUNDLE" ]] && echo "  - VST3       : $VST3_BUNDLE (et ~/.vst3/OneShot Forge.vst3)"
