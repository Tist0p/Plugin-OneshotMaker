#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "${ROOT_DIR}"

LOG_DIR="${ROOT_DIR}/logs"
mkdir -p "${LOG_DIR}"
LOG_FILE="${LOG_DIR}/train_vocals_intensive_$(date +%Y%m%d_%H%M%S).log"

export PYTHONUNBUFFERED=1
export PYTHONIOENCODING=UTF-8

CLIPS_PER_CAT="${CLIPS_PER_CAT:-400}"     # 4 x 400 = 1600 clips studio Kokoro
GAN_EPOCHS="${GAN_EPOCHS:-45}"
WARMUP_EPOCHS="${WARMUP_EPOCHS:-8}"
VITS_EPOCHS="${VITS_EPOCHS:-40}"
BATCH_SIZE="${BATCH_SIZE:-8}"
MEL_WEIGHT="${MEL_WEIGHT:-2.0}"
FORCE_REGEN="${FORCE_REGEN:-0}"

run_intensive() {
  local start_ts
  start_ts="$(date +%s)"

  echo "=== [OneShot Forge] ENTRAINEMENT INTENSIF DES 4 CATEGORIES VOCALES (Kokoro Teacher) ==="
  echo "Log        : ${LOG_FILE}"
  echo "Params     : CLIPS_PER_CAT=${CLIPS_PER_CAT} (x4), GAN_EPOCHS=${GAN_EPOCHS}, VITS_EPOCHS=${VITS_EPOCHS}, MEL_WEIGHT=${MEL_WEIGHT}"

  local KOKORO_DIR="${HOME}/Documents/OneShotForge/models/kokoro"
  local KOKORO_MODEL="${KOKORO_DIR}/kokoro-v1.0.onnx"
  if [[ ! -s "${KOKORO_MODEL}" ]]; then
    KOKORO_MODEL="${KOKORO_DIR}/kokoro-v1.0.int8.onnx"
  fi
  local KOKORO_VOICES="${KOKORO_DIR}/voices-v1.0.bin"

  if [[ ! -s "${KOKORO_MODEL}" || ! -s "${KOKORO_VOICES}" ]]; then
    echo "[1/3] Kokoro-82M non détecté — installation automatique..."
    bash "${ROOT_DIR}/setup_kokoro.sh"
    KOKORO_MODEL="${KOKORO_DIR}/kokoro-v1.0.onnx"
    [[ -s "${KOKORO_MODEL}" ]] || KOKORO_MODEL="${KOKORO_DIR}/kokoro-v1.0.int8.onnx"
  fi

  local KOKORO_PY="${ROOT_DIR}/model/.venv_kokoro/bin/python"
  if [[ ! -x "${KOKORO_PY}" ]]; then
    KOKORO_PY="$(command -v python3)"
  fi

  # 1/3 Generation du grand dataset enseignant Kokoro sur les 4 categories (reutilise si deja present)
  local MANIFEST_PATH="${ROOT_DIR}/model/data/manifest_kokoro_vocals.jsonl"
  local TARGET_CLIPS=$((CLIPS_PER_CAT * 4))
  local EXISTING_CLIPS=0
  if [[ -f "${MANIFEST_PATH}" ]]; then
    EXISTING_CLIPS="$(wc -l < "${MANIFEST_PATH}" | tr -d ' ')"
  fi

  echo ""
  if [[ "${FORCE_REGEN}" -eq 0 && "${EXISTING_CLIPS}" -ge "${TARGET_CLIPS}" ]]; then
    echo "--- [1/3] Dataset Kokoro déjà complet (${EXISTING_CLIPS}/${TARGET_CLIPS} clips) — réutilisé ! (FORCE_REGEN=1 pour regénérer) ---"
  else
    echo "--- [1/3] Génération dataset studio Kokoro (EN/FR x Femme/Homme = ${TARGET_CLIPS} clips) ---"
    "${KOKORO_PY}" -u "${ROOT_DIR}/model/scripts/generate_kokoro_dataset.py" \
      --model "${KOKORO_MODEL}" \
      --voices "${KOKORO_VOICES}" \
      --out-dir "${ROOT_DIR}/model/data/kokoro_studio" \
      --manifest "${MANIFEST_PATH}" \
      --clips-per-cat "${CLIPS_PER_CAT}"
  fi

  # Copie du script synthèse mis à jour vers ~/Documents/OneShotForge/scripts pour le VST3
  mkdir -p "${HOME}/Documents/OneShotForge/scripts"
  cp -f "${ROOT_DIR}/model/scripts/kokoro_synthesize.py" "${HOME}/Documents/OneShotForge/scripts/kokoro_synthesize.py"
  chmod +x "${HOME}/Documents/OneShotForge/scripts/kokoro_synthesize.py"

  # Selection venv PyTorch pour l'entrainement
  local TRAIN_PY="${ROOT_DIR}/model/.venv_tts/bin/python"
  if [[ ! -x "${TRAIN_PY}" ]]; then
    TRAIN_PY="${ROOT_DIR}/model/.venv/bin/python"
  fi
  if [[ ! -x "${TRAIN_PY}" ]]; then
    echo "[warn] Aucun venv PyTorch (.venv_tts / .venv) trouvé — lancement de setup_v4_tts_env.sh..."
    bash "${ROOT_DIR}/setup_v4_tts_env.sh"
    TRAIN_PY="${ROOT_DIR}/model/.venv_tts/bin/python"
  fi

  # 2/3 Entrainement intensif GAN multi-echelles focalise voix (mel-weight eleve)
  echo ""
  if [[ "${SKIP_GAN:-0}" -eq 1 ]]; then
    echo "--- [2/3] GAN vocal ignoré (SKIP_GAN=1) ---"
  else
    echo "--- [2/3] Entraînement intensif GAN vocal (epochs=${GAN_EPOCHS}, mel_weight=${MEL_WEIGHT}) ---"
    (
      cd "${ROOT_DIR}/model"
      "${TRAIN_PY}" -u scripts/train_kick_model.py \
        --manifest data/manifest_kokoro_vocals.jsonl \
        --arch gan \
        --epochs "${GAN_EPOCHS}" \
        --warmup-epochs "${WARMUP_EPOCHS}" \
        --batch-size "${BATCH_SIZE}" \
        --priority-types 4,23 \
        --priority-weight 3.0 \
        --mel-weight "${MEL_WEIGHT}" \
        --div-every 2 \
        --train-text-encoder \
        --out-ckpt checkpoints/vocal_intensive_gen.pt
    )
  fi

  # 3/3 Entrainement intensif acoustique lite-VITS sur le dataset Kokoro studio
  echo ""
  echo "--- [3/3] Entraînement intensif TTS acoustique lite-VITS (epochs=${VITS_EPOCHS}) ---"
  "${TRAIN_PY}" -u "${ROOT_DIR}/model/scripts/tts_vits_trainer.py" \
    --mode train-lite-vits \
    --dataset-dir "${ROOT_DIR}/model/data/kokoro_studio" \
    --out-dir "${ROOT_DIR}/model/artifacts/v4_tts_kokoro_intensive" \
    --epochs "${VITS_EPOCHS}" \
    --max-samples "$((CLIPS_PER_CAT * 4))"

  local end_ts elapsed_min
  end_ts="$(date +%s)"
  elapsed_min=$(( (end_ts - start_ts) / 60 ))
  echo ""
  echo "=== [OneShot Forge] ENTRAINEMENT INTENSIF TERMINE (${elapsed_min} min) ==="
  echo "  Dataset studio : ${ROOT_DIR}/model/data/kokoro_studio/ ($((CLIPS_PER_CAT * 4)) clips cible)"
  echo "  Checkpoint GAN : ${ROOT_DIR}/model/checkpoints/vocal_intensive_gen.pt"
  echo "  Artefacts TTS  : ${ROOT_DIR}/model/artifacts/v4_tts_kokoro_intensive/"
  echo "  Log complet    : ${LOG_FILE}"
  echo "  Astuce GPU gratuit (20x plus rapide) : importez model/data/kokoro_studio sur Kaggle/Colab (T4 gratuit)."
}

run_intensive 2>&1 | tee -a "${LOG_FILE}"
