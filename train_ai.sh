#!/usr/bin/env bash
set -euo pipefail

# Par defaut, entraine un modele dedie au Kick (evite de melanger 13 instruments
# incompatibles dans un petit GAN concu pour le Kick).
# Usage :
#   ./train_ai.sh         -> entrainement Kick dedie (recommande)
#   ./train_ai.sh all     -> entrainement experimental 13 instruments
TARGET_INSTRUMENT="${1:-kick}"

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

# Collecte automatique des retours humains disponibles
FEEDBACK_INPUTS=()
[[ -f "$HOME/Documents/OneShotForge/feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("$HOME/Documents/OneShotForge/feedback/feedback.jsonl")
[[ -f "data/human_feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("data/human_feedback/feedback.jsonl")
for extra_jsonl in data/retours_*/feedback.jsonl; do
  [[ -f "$extra_jsonl" ]] && FEEDBACK_INPUTS+=("$extra_jsonl")
done

RAW_FB_MANIFEST=""
if [[ "${#FEEDBACK_INPUTS[@]}" -gt 0 ]]; then
  python scripts/prepare_feedback_dataset.py --inputs "${FEEDBACK_INPUTS[@]}"
  [[ -s "data/feedback_manifest.jsonl" ]] && RAW_FB_MANIFEST="data/feedback_manifest.jsonl"
else
  echo "[OneShot Forge] Aucun fichier feedback.jsonl trouvé, entraînement sur le dataset standard."
fi

# Verification / generation du dataset de base
if [[ ! -s "data/manifest.jsonl" ]]; then
  echo "[OneShot Forge] Génération du dataset d'amorçage (1300 samples)..."
  python scripts/generate_synthetic_seed_dataset.py --count 1300
fi

# Filtrage strict par instrument cible (par defaut : kick uniquement)
MANIFEST_TO_USE="data/manifest.jsonl"
FB_TO_USE="$RAW_FB_MANIFEST"
CKPT_PATH="checkpoints/kick_gen.pt"

if [[ "$TARGET_INSTRUMENT" != "all" ]]; then
  MANIFEST_TO_USE="data/manifest_${TARGET_INSTRUMENT}.jsonl"
  python - "$TARGET_INSTRUMENT" "$MANIFEST_TO_USE" <<'PY'
import json, sys
from pathlib import Path
target = sys.argv[1].strip().lower()
out_path = Path(sys.argv[2])
kept = []
for line in Path("data/manifest.jsonl").read_text(encoding="utf-8").splitlines():
    if not line.strip():
        continue
    try:
        rec = json.loads(line)
        st = str(rec.get("sound_type", "kick")).strip().lower()
        if st == target or (target == "kick" and st == "0"):
            kept.append(line)
    except Exception:
        pass
out_path.write_text("\n".join(kept) + ("\n" if kept else ""), encoding="utf-8")
print(f"[OneShot Forge] Dataset filtre '{target}' : {len(kept)} samples -> {out_path}")
PY

  if [[ ! -s "$MANIFEST_TO_USE" ]]; then
    echo "[OneShot Forge] Aucun sample '$TARGET_INSTRUMENT' trouve dans data/manifest.jsonl : generation dediee..."
    python scripts/generate_synthetic_seed_dataset.py --count 240 --instruments "$TARGET_INSTRUMENT" --manifest "$MANIFEST_TO_USE"
  fi

  if [[ -n "$RAW_FB_MANIFEST" ]]; then
    FB_FILTERED="data/feedback_manifest_${TARGET_INSTRUMENT}.jsonl"
    python - "$TARGET_INSTRUMENT" "$RAW_FB_MANIFEST" "$FB_FILTERED" <<'PY'
import json, sys
from pathlib import Path
target = sys.argv[1].strip().lower()
src, dst = Path(sys.argv[2]), Path(sys.argv[3])
kept = []
for line in src.read_text(encoding="utf-8").splitlines():
    if not line.strip():
        continue
    try:
        rec = json.loads(line)
        st = str(rec.get("sound_type", rec.get("sound_type_name", "kick"))).strip().lower()
        if st == target or (target == "kick" and st == "0"):
            kept.append(line)
    except Exception:
        pass
dst.write_text("\n".join(kept) + ("\n" if kept else ""), encoding="utf-8")
print(f"[OneShot Forge] Feedbacks filtres '{target}' : {len(kept)} samples -> {dst}")
PY
    if [[ -s "$FB_FILTERED" ]]; then
      FB_TO_USE="$FB_FILTERED"
    else
      FB_TO_USE=""
    fi
  fi
fi

FEEDBACK_ARGS=()
if [[ -n "$FB_TO_USE" && -s "$FB_TO_USE" ]]; then
  FEEDBACK_ARGS+=(--feedback-manifest "$FB_TO_USE" --feedback-oversample 2)
fi

TRAIN_ARGS=(
  --manifest "$MANIFEST_TO_USE"
  --out-ckpt "$CKPT_PATH"
  --arch gan
  --epochs 35
  --warmup-epochs 8
  --batch-size 4
)
if [[ -f "$CKPT_PATH" ]]; then
  TRAIN_ARGS+=(--init-ckpt "$CKPT_PATH")
fi

echo "[OneShot Forge] Entrainement cible='$TARGET_INSTRUMENT' | manifest=$MANIFEST_TO_USE"
python scripts/train_kick_model.py "${TRAIN_ARGS[@]}" "${FEEDBACK_ARGS[@]}"
python scripts/export_onnx.py --ckpt "$CKPT_PATH"

if [[ "$TARGET_INSTRUMENT" == "all" ]]; then
  python scripts/verify_onnx.py --sound-type kick --out-wav exported/test_kick.wav
  python scripts/verify_onnx.py --sound-type snare --prompt "Snare acoustique sec snap click baguette" --duration-ms 240 --max-low-ratio 0.55 --out-wav exported/test_snare.wav
  python scripts/verify_onnx.py --sound-type hihat --prompt "Hihat ferme sec court tight crisp" --duration-ms 160 --max-low-ratio 0.25 --out-wav exported/test_hihat.wav
else
  python scripts/verify_onnx.py --sound-type "$TARGET_INSTRUMENT" --out-wav "exported/test_${TARGET_INSTRUMENT}.wav"
fi

mkdir -p "$TARGET_MODELS_DIR"
if [[ -f "$TARGET_MODELS_DIR/oneshot_kick_int8.onnx" ]]; then
  BACKUP_DIR="$HOME/Documents/OneShotForge/models_backup"
  mkdir -p "$BACKUP_DIR"
  cp -f "$TARGET_MODELS_DIR/"* "$BACKUP_DIR/" 2>/dev/null || true
  echo "[OneShot Forge] Sauvegarde de l'ancien modèle dans : $BACKUP_DIR"
fi
cp exported/oneshot_kick_int8.onnx exported/oneshot_text_encoder_int8.onnx exported/oneshot_model_meta.json "$TARGET_MODELS_DIR/"
echo "[OneShot Forge] Modèle ONNX ('$TARGET_INSTRUMENT') validé et copié dans : $TARGET_MODELS_DIR"
echo "[OneShot Forge] Les 12 autres instruments conservent la synthèse DSP calibrée (pas d'écrasement Kick)."
