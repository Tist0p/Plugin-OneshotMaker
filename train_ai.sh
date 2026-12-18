#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODEL_DIR="$ROOT_DIR/model"
TARGET_MODELS_DIR="$HOME/Documents/OneShotForge/models"

cd "$MODEL_DIR"

if [[ ! -d ".venv" ]]; then
  echo "[OneShot Forge] Environnement Python absent : création de model/.venv..."
  python3 -m venv .venv
  # shellcheck disable=SC1091
  source .venv/bin/activate
  pip install -r requirements.txt
else
  # shellcheck disable=SC1091
  source .venv/bin/activate
fi

# Collecte automatique de tous les retours humains disponibles (VST3 + Web + retours partagés)
FEEDBACK_INPUTS=()
[[ -f "$HOME/Documents/OneShotForge/feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("$HOME/Documents/OneShotForge/feedback/feedback.jsonl")
[[ -f "data/human_feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("data/human_feedback/feedback.jsonl")
for extra_jsonl in data/retours_*/feedback.jsonl; do
  [[ -f "$extra_jsonl" ]] && FEEDBACK_INPUTS+=("$extra_jsonl")
done

FEEDBACK_ARGS=()
if [[ "${#FEEDBACK_INPUTS[@]}" -gt 0 ]]; then
  python scripts/prepare_feedback_dataset.py --inputs "${FEEDBACK_INPUTS[@]}"
  if [[ -s "data/feedback_manifest.jsonl" ]]; then
    FEEDBACK_ARGS+=(--feedback-manifest "data/feedback_manifest.jsonl" --feedback-oversample 6)
  fi
else
  echo "[OneShot Forge] Aucun fichier feedback.jsonl trouvé, entraînement sur le dataset standard."
fi

if [[ ! -s "data/manifest.jsonl" && "${#FEEDBACK_ARGS[@]}" -eq 0 ]]; then
  echo "[OneShot Forge] Génération du dataset d'amorçage (400 kicks)..."
  python scripts/generate_synthetic_seed_dataset.py --count 400
fi

TRAIN_ARGS=(
  --arch gan
  --epochs 15
  --warmup-epochs 2
  --batch-size 4
)
if [[ -f "checkpoints/kick_gen.pt" ]]; then
  TRAIN_ARGS+=(--init-ckpt "checkpoints/kick_gen.pt")
fi

python scripts/train_kick_model.py "${TRAIN_ARGS[@]}" "${FEEDBACK_ARGS[@]}"
python scripts/export_onnx.py
python scripts/verify_onnx.py

mkdir -p "$TARGET_MODELS_DIR"
cp exported/oneshot_kick_int8.onnx exported/oneshot_text_encoder_int8.onnx "$TARGET_MODELS_DIR/"
echo "[OneShot Forge] Modèles ONNX mis à jour et copiés dans : $TARGET_MODELS_DIR"
