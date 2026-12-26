#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VENV_DIR="${ROOT_DIR}/model/.venv_tts"

if [[ -f "${VENV_DIR}/bin/activate" ]]; then
  # shellcheck disable=SC1091
  source "${VENV_DIR}/bin/activate"
fi

DATASET_DIR="${ROOT_DIR}/model/data/vocals_en_female/LJSpeech-1.1"
ALIGNED_DIR="${ROOT_DIR}/model/data/vocals_en_female/aligned_words"
OUT_DIR="${ROOT_DIR}/model/artifacts/v4_tts"
TTS_MODE="${TTS_MODE:-train-lite-vits}"
ALIGN_ENGINE="${ALIGN_ENGINE:-auto}"
EPOCHS="${EPOCHS:-25}"
MAX_UTTERANCES="${MAX_UTTERANCES:-1500}"

echo "=== [OneShot Forge V4 TTS] Pipeline Voix Dédié (VITS / Piper + Alignement Forcé) ==="
python3 "${ROOT_DIR}/model/scripts/prepare_v4_tts_env.py" --dataset-dir "${DATASET_DIR}"

if [[ ! -d "${DATASET_DIR}/wavs" && -d "${ROOT_DIR}/model/data/downloads/LJSpeech-1.1/wavs" ]]; then
  DATASET_DIR="${ROOT_DIR}/model/data/downloads/LJSpeech-1.1"
fi

if [[ ! -d "${DATASET_DIR}/wavs" ]]; then
  echo "[V4 TTS] LJSpeech-1.1 introuvable — téléchargement..."
  python3 "${ROOT_DIR}/model/scripts/download_en_female_vocals.py" \
    --source ljspeech \
    --downloads-dir "${ROOT_DIR}/model/data/vocals_en_female" \
    --out-dir "${ROOT_DIR}/model/data/raw_vocals/en_female" \
    --no-download-piper
fi

echo "[V4 TTS] 1/2 Alignement forcé mot-à-mot (engine=${ALIGN_ENGINE})..."
python3 "${ROOT_DIR}/model/scripts/align_ljspeech_words.py" \
  --dataset-dir "${DATASET_DIR}" \
  --out-dir "${ALIGNED_DIR}" \
  --engine "${ALIGN_ENGINE}" \
  --max-utterances "${MAX_UTTERANCES}"

echo "[V4 TTS] 2/2 Entraînement TTS dédié (mode=${TTS_MODE}, epochs=${EPOCHS})..."
EXTRA_ARGS=()
if [[ -n "${RESUME_CKPT:-}" ]]; then
  EXTRA_ARGS+=(--resume-checkpoint "${RESUME_CKPT}")
fi
if [[ "${USE_GPU:-0}" == "1" ]]; then
  EXTRA_ARGS+=(--accelerator gpu)
fi

python3 "${ROOT_DIR}/model/scripts/tts_vits_trainer.py" \
  --mode "${TTS_MODE}" \
  --dataset-dir "${DATASET_DIR}" \
  --out-dir "${OUT_DIR}" \
  --epochs "${EPOCHS}" \
  "${EXTRA_ARGS[@]}"

echo "=== [OneShot Forge V4 TTS] Terminé -> ${OUT_DIR} ==="
