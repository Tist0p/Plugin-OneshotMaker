#!/usr/bin/env bash
set -euo pipefail

# Entraînement V3 focalisé sur les nouveaux instruments (Synthés x5, Pluck, Vocals FR/EN)
# avec priorité majoritaire sur la VOIX et durée divisée par ~2 par rapport à train_ai.sh.
#
# Usage :
#   ./train.sh               -> Mode recommandé (GAN ~2x plus rapide, ~62% Voix FR/EN + 6 synthés/pluck)
#   ./train.sh --fast        -> Aperçu ultra-rapide (architecture compact, résultat testable le jour même)
#   ./train.sh --vocals-only -> 100% dédié aux Voix FR/EN (GAN)
#   ./train.sh --regen       -> Force la régénération du dataset d'amorçage V3 (combinable avec un autre flag)
#
# Astuce qualité voix : déposez vos vrais enregistrements .wav secs (0.3-1.2s) dans :
#   model/data/raw_vocals/en/*.wav   et   model/data/raw_vocals/fr/*.wav
# Ils seront intégrés automatiquement à l'entraînement !

MODE="default"
FORCE_REGEN=0
for arg in "$@"; do
  case "$arg" in
    --fast)        MODE="fast" ;;
    --vocals-only) MODE="vocals" ;;
    --regen)       FORCE_REGEN=1 ;;
    -h|--help)
      sed -n '4,16p' "$0"
      exit 0
      ;;
    *)
      echo "[OneShot Forge V3] Option inconnue : $arg (utiliser --fast, --vocals-only, --regen)"
      exit 1
      ;;
  esac
done

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODEL_DIR="$ROOT_DIR/model"
cd "$MODEL_DIR"

if [[ ! -d ".venv" ]]; then
  echo "[OneShot Forge V3] Création de l'environnement Python model/.venv..."
  python3 -m venv .venv
  # shellcheck disable=SC1091
  source .venv/bin/activate
  pip install -r requirements.txt
else
  # shellcheck disable=SC1091
  source .venv/bin/activate
fi

# Paramètres selon le mode choisi
SYNTH_LIST="synth_lead,synth_pad,synth_stab,synth_acid,synth_brass,pluck"
VOCAL_LIST="vocal_en,vocal_fr"
if [[ "$MODE" == "fast" ]]; then
  ARCH="compact"
  EPOCHS=14
  WARMUP=0
  VOCAL_COUNT=180
  SYNTH_COUNT=120
  PRIORITY_WEIGHT="6.0"
  DIV_EVERY=1
  BATCH_SIZE=4
  CKPT_PATH="checkpoints/v3_fast_compact.pt"
  OUT_DIR="exported/v3_fast"
elif [[ "$MODE" == "vocals" ]]; then
  ARCH="gan"
  EPOCHS=18
  WARMUP=4
  VOCAL_COUNT=360
  SYNTH_COUNT=0
  PRIORITY_WEIGHT="1.0"
  DIV_EVERY=2
  BATCH_SIZE=4
  CKPT_PATH="checkpoints/v3_vocals_only.pt"
  OUT_DIR="exported/v3_vocals"
else
  ARCH="gan"
  EPOCHS=18
  WARMUP=4
  VOCAL_COUNT=280
  SYNTH_COUNT=180
  PRIORITY_WEIGHT="5.0"
  DIV_EVERY=2
  BATCH_SIZE=4
  CKPT_PATH="checkpoints/v3_vocals_synth.pt"
  OUT_DIR="exported/v3"
fi

SEED_DIR="data/processed_v3"
VOCAL_MANIFEST="data/manifest_v3_vocals.jsonl"
SYNTH_MANIFEST="data/manifest_v3_synths.jsonl"
MERGED_MANIFEST="data/manifest_v3.jsonl"
[[ "$MODE" == "vocals" ]] && MERGED_MANIFEST="data/manifest_v3_vocals_only.jsonl"

mkdir -p "$SEED_DIR" checkpoints "$OUT_DIR" data/raw_vocals/en data/raw_vocals/fr

if [[ "$FORCE_REGEN" -eq 1 || ! -s "$VOCAL_MANIFEST" ]]; then
  echo "[OneShot Forge V3] Génération seed Voix FR/EN (${VOCAL_COUNT} samples)..."
  python scripts/generate_synthetic_seed_dataset.py \
    --count "$VOCAL_COUNT" \
    --instruments "$VOCAL_LIST" \
    --out-dir "$SEED_DIR" \
    --manifest "$VOCAL_MANIFEST"
fi

if [[ "$SYNTH_COUNT" -gt 0 && ( "$FORCE_REGEN" -eq 1 || ! -s "$SYNTH_MANIFEST" ) ]]; then
  echo "[OneShot Forge V3] Génération seed Synthés x5 + Pluck (${SYNTH_COUNT} samples)..."
  python scripts/generate_synthetic_seed_dataset.py \
    --count "$SYNTH_COUNT" \
    --instruments "$SYNTH_LIST" \
    --out-dir "$SEED_DIR" \
    --manifest "$SYNTH_MANIFEST"
fi

# Assemblage du manifest + ingestion automatique de vrais samples vocaux s'il y en a
python - "$VOCAL_MANIFEST" "$SYNTH_MANIFEST" "$MERGED_MANIFEST" "$SYNTH_COUNT" <<'PY'
import json
import sys
from pathlib import Path
import numpy as np
import soundfile as sf

vocal_manifest = Path(sys.argv[1])
synth_manifest = Path(sys.argv[2])
out_manifest = Path(sys.argv[3])
synth_count = int(sys.argv[4])

SAMPLE_RATE = 44100
FIXED_SAMPLES = int(1.20 * SAMPLE_RATE)

lines = []
if vocal_manifest.exists():
    lines.extend([l for l in vocal_manifest.read_text(encoding="utf-8").splitlines() if l.strip()])
if synth_count > 0 and synth_manifest.exists():
    lines.extend([l for l in synth_manifest.read_text(encoding="utf-8").splitlines() if l.strip()])

real_dir = Path("data/raw_vocals")
prep_dir = Path("data/processed_real_vocals")
prep_dir.mkdir(parents=True, exist_ok=True)
real_added = 0

for lang, st_name, default_prompt in (
    ("en", "vocal_en", "natural real recorded human voice dry clean english"),
    ("fr", "vocal_fr", "voix humaine reelle enregistree seche naturelle francais"),
):
    lang_dir = real_dir / lang
    if not lang_dir.exists():
        continue
    for wav_path in sorted(lang_dir.glob("*.wav")):
        try:
            audio, sr = sf.read(wav_path, dtype="float32", always_2d=False)
            if audio.ndim > 1:
                audio = audio.mean(axis=1)
            if sr != SAMPLE_RATE and len(audio) > 1:
                x_old = np.linspace(0.0, 1.0, len(audio), endpoint=False)
                new_len = max(1, int(round(len(audio) * SAMPLE_RATE / float(sr))))
                x_new = np.linspace(0.0, 1.0, new_len, endpoint=False)
                audio = np.interp(x_new, x_old, audio).astype(np.float32)
            peak = float(np.max(np.abs(audio))) if len(audio) else 0.0
            if peak < 1e-4:
                continue
            audio = (audio / peak) * 0.92
            dur_ms = int(np.clip(round((min(len(audio), FIXED_SAMPLES) / SAMPLE_RATE) * 1000.0), 180, 1180))
            padded = np.zeros(FIXED_SAMPLES, dtype=np.float32)
            copy_n = min(len(audio), FIXED_SAMPLES)
            padded[:copy_n] = audio[:copy_n]
            dst = prep_dir / f"real_{lang}_{real_added:04d}.wav"
            sf.write(dst, padded, SAMPLE_RATE, subtype="PCM_24")
            lines.append(json.dumps({
                "file": str(dst),
                "source_name": wav_path.name,
                "duration_ms": dur_ms,
                "sub_hz": 55.0,
                "genre": "Techno",
                "prompt": default_prompt,
                "category": "vocal",
                "sound_type": st_name,
            }, ensure_ascii=False))
            real_added += 1
        except Exception as exc:
            print(f"[Avertissement] Impossible de lire {wav_path}: {exc}")

out_manifest.write_text("\n".join(lines) + ("\n" if lines else ""), encoding="utf-8")
print(f"[OneShot Forge V3] Manifest pret : {len(lines)} samples (dont {real_added} vrais WAV vocaux) -> {out_manifest}")
PY

# Collecte des feedbacks humains uniquement pour les instruments V3 (sans polluer avec le Kick)
FEEDBACK_INPUTS=()
[[ -f "$HOME/Documents/OneShotForge/feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("$HOME/Documents/OneShotForge/feedback/feedback.jsonl")
[[ -f "data/human_feedback/feedback.jsonl" ]] && FEEDBACK_INPUTS+=("data/human_feedback/feedback.jsonl")
for extra_jsonl in data/retours_*/feedback.jsonl; do
  [[ -f "$extra_jsonl" ]] && FEEDBACK_INPUTS+=("$extra_jsonl")
done

FB_ARGS=()
if [[ "${#FEEDBACK_INPUTS[@]}" -gt 0 ]]; then
  python scripts/prepare_feedback_dataset.py --inputs "${FEEDBACK_INPUTS[@]}" || true
  if [[ -s "data/feedback_manifest.jsonl" ]]; then
    FB_V3="data/feedback_manifest_v3.jsonl"
    python - "$MODE" "$FB_V3" <<'PY'
import json, sys
from pathlib import Path
mode = sys.argv[1]
dst = Path(sys.argv[2])
allowed = {"4", "23", "vocal", "vocal_en", "vocal_fr"}
if mode != "vocals":
    allowed |= {"3", "18", "19", "20", "21", "22", "synth", "synth_lead", "synth_pad", "synth_stab", "synth_acid", "synth_brass", "pluck"}
kept = []
for line in Path("data/feedback_manifest.jsonl").read_text(encoding="utf-8").splitlines():
    if not line.strip():
        continue
    try:
        rec = json.loads(line)
        st = str(rec.get("sound_type", rec.get("sound_type_name", ""))).strip().lower()
        if st in allowed:
            kept.append(line)
    except Exception:
        pass
dst.write_text("\n".join(kept) + ("\n" if kept else ""), encoding="utf-8")
print(f"[OneShot Forge V3] Feedbacks V3 retenus : {len(kept)}")
PY
    [[ -s "$FB_V3" ]] && FB_ARGS+=(--feedback-manifest "$FB_V3" --feedback-oversample 3)
  fi
fi

TRAIN_ARGS=(
  --manifest "$MERGED_MANIFEST"
  --out-ckpt "$CKPT_PATH"
  --arch "$ARCH"
  --epochs "$EPOCHS"
  --warmup-epochs "$WARMUP"
  --batch-size "$BATCH_SIZE"
  --div-every "$DIV_EVERY"
)
if [[ "$SYNTH_COUNT" -gt 0 ]]; then
  TRAIN_ARGS+=(--priority-types "4,23" --priority-weight "$PRIORITY_WEIGHT")
fi
if [[ -f "$CKPT_PATH" ]]; then
  TRAIN_ARGS+=(--init-ckpt "$CKPT_PATH")
fi

echo "================================================================="
echo "[OneShot Forge V3] Mode=$MODE | Arch=$ARCH | Epochs=$EPOCHS | DivEvery=$DIV_EVERY"
echo "[OneShot Forge V3] Checkpoint=$CKPT_PATH (le modèle Kick existant reste intact)"
echo "================================================================="

python scripts/train_kick_model.py "${TRAIN_ARGS[@]}" "${FB_ARGS[@]}"
python scripts/export_onnx.py --ckpt "$CKPT_PATH" --out-dir "$OUT_DIR" --arch "$ARCH"

python scripts/verify_onnx.py \
  --onnx "$OUT_DIR/oneshot_kick_int8.onnx" \
  --text-onnx "$OUT_DIR/oneshot_text_encoder_int8.onnx" \
  --sound-type vocal_fr \
  --prompt "Voix femme douce et chuchotee aerienne francais" \
  --duration-ms 900 \
  --out-wav "$OUT_DIR/test_vocal_fr.wav"

python scripts/verify_onnx.py \
  --onnx "$OUT_DIR/oneshot_kick_int8.onnx" \
  --text-onnx "$OUT_DIR/oneshot_text_encoder_int8.onnx" \
  --sound-type vocal_en \
  --prompt "Deep male robot vocoder voice crisp english" \
  --duration-ms 900 \
  --out-wav "$OUT_DIR/test_vocal_en.wav"

if [[ "$SYNTH_COUNT" -gt 0 ]]; then
  python scripts/verify_onnx.py \
    --onnx "$OUT_DIR/oneshot_kick_int8.onnx" \
    --text-onnx "$OUT_DIR/oneshot_text_encoder_int8.onnx" \
    --sound-type synth_acid \
    --prompt "Acid 303 scream haute resonance" \
    --duration-ms 480 \
    --out-wav "$OUT_DIR/test_synth_acid.wav"
fi

echo "================================================================="
echo "[OneShot Forge V3] Terminé !"
echo "  Modèle ONNX exporté : $OUT_DIR/oneshot_kick_int8.onnx"
echo "  Aperçus audio WAV   : $OUT_DIR/test_vocal_fr.wav, $OUT_DIR/test_vocal_en.wav"
echo "  Note : le modèle Kick dédié (train_ai.sh) n'a PAS été écrasé."
echo "================================================================="
