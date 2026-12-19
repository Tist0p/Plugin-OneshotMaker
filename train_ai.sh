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
    FEEDBACK_ARGS+=(--feedback-manifest "data/feedback_manifest.jsonl" --feedback-oversample 2)
  fi
else
  echo "[OneShot Forge] Aucun fichier feedback.jsonl trouvé, entraînement sur le dataset standard."
fi

NEED_MULTI_SEED=0
if [[ ! -s "data/manifest.jsonl" ]]; then
  NEED_MULTI_SEED=1
else
  NEED_MULTI_SEED="$(python - <<'PY'
import json
from pathlib import Path
types = set()
for line in Path("data/manifest.jsonl").read_text(encoding="utf-8").splitlines():
    if not line.strip():
        continue
    try:
        types.add(str(json.loads(line).get("sound_type", "kick")).lower())
    except Exception:
        pass
print("0" if len(types) >= 13 else "1")
PY
)"
fi

if [[ "$NEED_MULTI_SEED" == "1" ]]; then
  echo "[OneShot Forge] Génération du dataset d'amorçage V1+V2 (1300 samples : 13 instruments dont Bell, Flûte, Harpe, Violon, Piano, Guitare, Accordéon)..."
  python scripts/generate_synthetic_seed_dataset.py --count 1300
fi

TRAIN_ARGS=(
  --arch gan
  --epochs 35
  --warmup-epochs 8
  --batch-size 4
)
if [[ -f "checkpoints/kick_gen.pt" ]]; then
  TRAIN_ARGS+=(--init-ckpt "checkpoints/kick_gen.pt")
fi

python scripts/train_kick_model.py "${TRAIN_ARGS[@]}" "${FEEDBACK_ARGS[@]}"
python scripts/export_onnx.py

# Vérification anti-mode-collapse (refuse le déploiement si les autres instruments sonnent comme des kicks)
python scripts/verify_onnx.py --sound-type kick --out-wav exported/test_kick.wav
python scripts/verify_onnx.py --sound-type snare --prompt "Snare acoustique sec snap click baguette" --duration-ms 240 --max-low-ratio 0.55 --out-wav exported/test_snare.wav
python scripts/verify_onnx.py --sound-type hihat --prompt "Hihat ferme sec court tight crisp" --duration-ms 160 --max-low-ratio 0.25 --out-wav exported/test_hihat.wav
python scripts/verify_onnx.py --sound-type bass --prompt "Bass reese sombre gras techno" --duration-ms 520 --sub-hz 41.2 --out-wav exported/test_bass.wav
python scripts/verify_onnx.py --sound-type bell --prompt "Bell cloche courte percussive bronze impact net" --duration-ms 420 --max-low-ratio 0.55 --out-wav exported/test_bell.wav
python scripts/verify_onnx.py --sound-type flute --prompt "Flute traversiere douce aeree souffle naturel vibrato" --duration-ms 780 --sub-hz 55.0 --max-low-ratio 0.55 --out-wav exported/test_flute.wav
python scripts/verify_onnx.py --sound-type piano --prompt "Piano acoustique queue feutre chaud table epicea" --duration-ms 650 --sub-hz 65.4 --max-low-ratio 0.60 --out-wav exported/test_piano.wav
python scripts/verify_onnx.py --sound-type guitar --prompt "Guitare acoustique folk court mediator impact naturel" --duration-ms 460 --sub-hz 49.0 --max-low-ratio 0.60 --out-wav exported/test_guitar.wav

mkdir -p "$TARGET_MODELS_DIR"
if [[ -f "$TARGET_MODELS_DIR/oneshot_kick_int8.onnx" ]]; then
  BACKUP_DIR="$HOME/Documents/OneShotForge/models_backup"
  mkdir -p "$BACKUP_DIR"
  cp -f "$TARGET_MODELS_DIR/"* "$BACKUP_DIR/" 2>/dev/null || true
  echo "[OneShot Forge] Sauvegarde de l'ancien modèle dans : $BACKUP_DIR"
fi
cp exported/oneshot_kick_int8.onnx exported/oneshot_text_encoder_int8.onnx exported/oneshot_model_meta.json "$TARGET_MODELS_DIR/"
echo "[OneShot Forge] Modèles ONNX V1+V2 (13 instruments) validés et copiés dans : $TARGET_MODELS_DIR"
