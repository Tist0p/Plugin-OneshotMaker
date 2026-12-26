#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${ROOT_DIR}"

LOG_DIR="${ROOT_DIR}/logs"
mkdir -p "${LOG_DIR}"
LOG_FILE="${LOG_DIR}/run_all_$(date +%Y%m%d_%H%M%S).log"

SKIP_PULL=0
SKIP_TRAIN=0
for arg in "$@"; do
  case "$arg" in
    --skip-pull) SKIP_PULL=1 ;;
    --skip-train) SKIP_TRAIN=1 ;;
    -h|--help)
      cat <<'EOF'
Usage: ./run_all.sh [--skip-pull] [--skip-train]

Lance tout le pipeline OneShot Forge de bout en bout sans intervention manuelle :
  1. git pull (./pull.sh)
  2. Compilation VST3 + Standalone + CTest (./compile.sh)
  3. Validation pluginval (./scripts/run_pluginval.sh plugin-vst3/build-onnx)
  4. Packaging archive Linux Release (./scripts/release_linux.sh plugin-vst3/build-onnx)
  5. Installation env V4 TTS (./setup_v4_tts_env.sh)
  6. Alignement force + entrainement V4 TTS (./train_v4_tts.sh)

Tout est journalise dans logs/run_all_<date>.log.
EOF
      exit 0
      ;;
  esac
done

run_pipeline() {
  local start_ts
  start_ts="$(date +%s)"

  echo "=== [OneShot Forge] Execution complete — $(date) ==="
  echo "Log : ${LOG_FILE}"

  if [[ "${SKIP_PULL}" -eq 0 ]]; then
    echo ""
    echo "--- [1/6] pull.sh ---"
    chmod +x ./pull.sh 2>/dev/null || true
    bash ./pull.sh
  else
    echo "--- [1/6] pull.sh ignore (--skip-pull) ---"
  fi

  chmod +x ./compile.sh ./setup_v4_tts_env.sh ./train_v4_tts.sh \
           ./scripts/run_pluginval.sh ./scripts/release_linux.sh

  echo ""
  echo "--- [2/6] compile.sh (VST3 + Standalone + CTest) ---"
  ./compile.sh

  echo ""
  echo "--- [3/6] scripts/run_pluginval.sh ---"
  ./scripts/run_pluginval.sh "${ROOT_DIR}/plugin-vst3/build-onnx"

  echo ""
  echo "--- [4/6] scripts/release_linux.sh ---"
  ./scripts/release_linux.sh "${ROOT_DIR}/plugin-vst3/build-onnx"

  if [[ "${SKIP_TRAIN}" -eq 0 ]]; then
    echo ""
    echo "--- [5/6] setup_v4_tts_env.sh ---"
    ./setup_v4_tts_env.sh

    echo ""
    echo "--- [6/6] train_v4_tts.sh ---"
    ./train_v4_tts.sh
  else
    echo "--- [5/6 & 6/6] V4 TTS ignores (--skip-train) ---"
  fi

  local end_ts elapsed_min
  end_ts="$(date +%s)"
  elapsed_min=$(( (end_ts - start_ts) / 60 ))
  echo ""
  echo "=== [OneShot Forge] TOUT EST TERMINE (${elapsed_min} min) — $(date) ==="
  echo "Archive Linux : ${ROOT_DIR}/dist/"
  echo "Sortie V4 TTS : ${ROOT_DIR}/model/artifacts/v4_tts/"
  echo "Log complet   : ${LOG_FILE}"
}

run_pipeline 2>&1 | tee -a "${LOG_FILE}"
