#!/usr/bin/env bash
set -euo pipefail

# Entraînement V3 dédié UNIQUEMENT aux voix FÉMININES ANGLAISES (sound_type=vocal_en).
# Les autres voix (EN Male, FR Female, FR Male) restent utilisables dans le plugin
# et sont planifiées pour la V4 (alignement phonémique / TTS neuronal type VITS).
#
# Usage :
#   ./train_vocal_en_female.sh                         -> LJSpeech-1.1 + Piper (2500 clips), GAN 30 epochs
#   ./train_vocal_en_female.sh --source ljspeech       -> 100 % vraies voix studio humaines (LJSpeech-1.1)
#   ./train_vocal_en_female.sh --source piper          -> Téléchargement rapide via 4 voix Piper EN Female
#   ./train_vocal_en_female.sh --max-clips 4000        -> Dataset plus grand (plus riche, plus long)
#   ./train_vocal_en_female.sh --epochs 40             -> Entraînement plus long
#   ./train_vocal_en_female.sh --fast                  -> Test rapide (compact, 18 epochs)
#   ./train_vocal_en_female.sh --download-only         -> Télécharge et prépare uniquement le dataset
#   ./train_vocal_en_female.sh --regen                 -> Force la re-préparation du dataset en_female

SOURCE="both"
MAX_CLIPS=2500
EPOCHS=30
WARMUP=6
FAST=0
DOWNLOAD_ONLY=0
FORCE_REGEN=0
ARCH="gan"
MEL_WEIGHT="1.8"
DIV_EVERY=2
BATCH_SIZE=4

while [[ $# -gt 0 ]]; do
  case "$1" in
    --source)
      SOURCE="${2:-both}"
      shift 2
      ;;
    --max-clips)
      MAX_CLIPS="${2:-2500}"
      shift 2
      ;;
    --epochs)
      EPOCHS="${2:-30}"
      shift 2
      ;;
    --fast)
      FAST=1
      ARCH="compact"
      EPOCHS=18
      WARMUP=0
      DIV_EVERY=1
      MEL_WEIGHT="1.6"
      shift
      ;;
    --download-only)
      DOWNLOAD_ONLY=1
      shift
      ;;
    --regen)
      FORCE_REGEN=1
      shift
      ;;
    -h|--help)
      sed -n '4,16p' "$0"
      exit 0
      ;;
    *)
      echo "[EN-Female] Option inconnue : $1"
      exit 1
      ;;
  esac
done

case "$SOURCE" in
  ljspeech|piper|both) ;;
  *)
    echo "[EN-Female] --source invalide : $SOURCE (attendu : ljspeech, piper ou both)"
    exit 1
    ;;
esac

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODEL_DIR="$ROOT_DIR/model"
cd "$MODEL_DIR"

if [[ ! -d ".venv" ]]; then
  echo "[EN-Female] Création de l'environnement Python model/.venv..."
  python3 -m venv .venv
  # shellcheck disable=SC1091
  source .venv/bin/activate
  pip install --upgrade pip >/dev/null
  pip install -r requirements.txt
else
  # shellcheck disable=SC1091
  source .venv/bin/activate
fi

DATA_DIR="data/raw_vocals/en_female"
META_FILE="$DATA_DIR/_metadata_vocals.jsonl"
MANIFEST_FILE="data/manifest_v3_vocal_en_female.jsonl"
CKPT_PATH="checkpoints/v3_vocal_en_female.pt"
OUT_DIR="exported/v3_vocal_en_female"
[[ "$FAST" -eq 1 ]] && CKPT_PATH="checkpoints/v3_vocal_en_female_fast.pt" && OUT_DIR="exported/v3_vocal_en_female_fast"

mkdir -p "$DATA_DIR" checkpoints "$OUT_DIR"

EXISTING_WAVS=$(find "$DATA_DIR" -maxdepth 1 -name '*.wav' 2>/dev/null | wc -l | tr -d ' ')
if [[ "$FORCE_REGEN" -eq 1 || "$EXISTING_WAVS" -lt 200 || ! -s "$META_FILE" ]]; then
  echo "[EN-Female] Préparation du dataset vocal EN Female (source=$SOURCE, max-clips=$MAX_CLIPS)..."
  python scripts/download_en_female_vocals.py \
    --source "$SOURCE" \
    --max-clips "$MAX_CLIPS" \
    --out-dir "$DATA_DIR" \
    --downloads-dir "data/downloads"
else
  echo "[EN-Female] Dataset existant réutilisé : $EXISTING_WAVS WAVs dans $DATA_DIR"
fi

if [[ "$DOWNLOAD_ONLY" -eq 1 ]]; then
  echo "[EN-Female] Téléchargement terminé (--download-only). Lancez ./train_vocal_en_female.sh pour entraîner."
  exit 0
fi

# Construction du manifeste d'entraînement 100% EN Female (zéro seed formantique synthétique !)
python - "$DATA_DIR" "$META_FILE" "$MANIFEST_FILE" "$OUT_DIR/tts_dataset_manifest.jsonl" <<'PY'
import json, sys
from pathlib import Path

data_dir = Path(sys.argv[1])
meta_path = Path(sys.argv[2])
manifest_path = Path(sys.argv[3])
tts_manifest_path = Path(sys.argv[4])

items = []
tts_items = []
for line in meta_path.read_text(encoding="utf-8").splitlines():
    if not line.strip():
        continue
    rec = json.loads(line)
    wav_path = data_dir / rec["file"]
    if not wav_path.is_file():
        continue
    items.append({
        "file": str(wav_path.resolve()),
        "prompt": rec.get("prompt", "female voice clear dry studio english"),
        "genre": rec.get("genre", "Pop / Vocal"),
        "sound_type": 4,  # vocal_en
        "duration_ms": int(rec.get("duration_ms", 900)),
        "sub_hz": float(rec.get("sub_hz", 220.0)),
        "gender": "female",
        "lang": "en",
        "text": rec.get("text", ""),
        "full_text": rec.get("full_text", ""),
        "transcript_scope": rec.get("transcript_scope", "unknown"),
        "source": rec.get("source", "unknown"),
        "sample_weight": 1.2 if rec.get("source") == "ljspeech_1.1" else 1.0,
    })
    if rec.get("full_text"):
        tts_items.append({
            "file": str(wav_path.resolve()),
            "text": rec.get("text", ""),
            "full_text": rec.get("full_text", ""),
            "transcript_scope": rec.get("transcript_scope", "unknown"),
            "lang": "en",
            "gender": "female",
            "speaker": rec.get("speaker", "en_female"),
            "duration_ms": int(rec.get("duration_ms", 900)),
        })

manifest_path.write_text("\n".join(json.dumps(x, ensure_ascii=False) for x in items) + ("\n" if items else ""), encoding="utf-8")
tts_manifest_path.write_text("\n".join(json.dumps(x, ensure_ascii=False) for x in tts_items) + ("\n" if tts_items else ""), encoding="utf-8")
print(f"[EN-Female] Manifeste GAN prêt : {len(items)} clips -> {manifest_path}")
print(f"[EN-Female] Manifeste TTS V4 prêt (avec textes exacts) : {len(tts_items)} entrées -> {tts_manifest_path}")
PY

TRAIN_ARGS=(
  --manifest "$MANIFEST_FILE"
  --out-ckpt "$CKPT_PATH"
  --arch "$ARCH"
  --epochs "$EPOCHS"
  --warmup-epochs "$WARMUP"
  --batch-size "$BATCH_SIZE"
  --div-every "$DIV_EVERY"
  --mel-weight "$MEL_WEIGHT"
)
if [[ -f "$CKPT_PATH" ]]; then
  TRAIN_ARGS+=(--init-ckpt "$CKPT_PATH")
fi

echo "================================================================="
echo "[EN-Female V3] Entraînement 100 % English Female"
echo "  Arch=$ARCH | Epochs=$EPOCHS | MelW=$MEL_WEIGHT | DivEvery=$DIV_EVERY"
echo "  Checkpoint=$CKPT_PATH (Kick / train.sh / train_ai.sh intacts)"
echo "  Autres voix (EN Male, FR Female, FR Male) réservées pour la V4."
echo "================================================================="

python scripts/train_kick_model.py "${TRAIN_ARGS[@]}"
python scripts/export_onnx.py --ckpt "$CKPT_PATH" --out-dir "$OUT_DIR" --arch "$ARCH"

python scripts/verify_onnx.py \
  --onnx "$OUT_DIR/oneshot_kick_int8.onnx" \
  --text-onnx "$OUT_DIR/oneshot_text_encoder_int8.onnx" \
  --sound-type vocal_en \
  --prompt "female voice clear dry studio english natural 220hz" \
  --duration-ms 950 \
  --out-wav "$OUT_DIR/test_vocal_en_female.wav"

echo "================================================================="
echo "[EN-Female V3] Terminé !"
echo "  Modèle ONNX exporté  : $OUT_DIR/oneshot_kick_int8.onnx"
echo "  Aperçu audio WAV     : $OUT_DIR/test_vocal_en_female.wav"
echo "  Manifeste TTS (V4)   : $OUT_DIR/tts_dataset_manifest.jsonl"
echo "================================================================="
