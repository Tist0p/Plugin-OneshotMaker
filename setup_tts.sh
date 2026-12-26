#!/usr/bin/env bash
set -euo pipefail

# Installe le moteur TTS local Piper ONNX + plusieurs voix officielles FR/EN (homme + femme,
# 100% hors-ligne ensuite dans le VST3) ET génère une grande banque de samples vocaux secs
# avec métadonnées riches dans model/data/raw_vocals/{en,fr}/ prêts pour ./train.sh.
#
# Usage :
#   ./setup_tts.sh                        -> Installe Piper + voix FR/EN + génère 480 WAV secs (240 EN + 240 FR)
#   ./setup_tts.sh --samples-per-lang 360 -> Génère 360 WAV secs par langue (720 au total)
#   ./setup_tts.sh --no-samples           -> Installe uniquement Piper + les modèles ONNX pour le VST3
#   ./setup_tts.sh --models-only          -> Télécharge uniquement les modèles ONNX dans ~/Documents/OneShotForge/models/tts/

SAMPLES_PER_LANG=240
GEN_SAMPLES=1
MODELS_ONLY=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --no-samples)
      GEN_SAMPLES=0
      shift
      ;;
    --models-only)
      MODELS_ONLY=1
      GEN_SAMPLES=0
      shift
      ;;
    --samples-per-lang)
      SAMPLES_PER_LANG="${2:-240}"
      shift 2
      ;;
    -h|--help)
      sed -n '4,13p' "$0"
      exit 0
      ;;
    *)
      echo "[OneShot Forge TTS] Option inconnue : $1"
      exit 1
      ;;
  esac
done

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
MODEL_DIR="$ROOT_DIR/model"
TTS_ROOT="$HOME/Documents/OneShotForge/models/tts"
FR_DIR="$TTS_ROOT/fr"
EN_DIR="$TTS_ROOT/en"
BIN_DIR="$TTS_ROOT/piper"

mkdir -p "$FR_DIR" "$EN_DIR" "$BIN_DIR"

download_file() {
  local url="$1"
  local dst="$2"
  local optional="${3:-0}"
  if [[ -s "$dst" ]]; then
    echo "[TTS] Déjà présent : $(basename "$dst")"
    return 0
  fi
  echo "[TTS] Téléchargement : $(basename "$dst")..."
  if command -v curl >/dev/null 2>&1; then
    if curl -fL --retry 3 --connect-timeout 20 -o "$dst.tmp" "$url"; then
      mv "$dst.tmp" "$dst"
      return 0
    fi
  elif command -v wget >/dev/null 2>&1; then
    if wget -q --show-progress -O "$dst.tmp" "$url"; then
      mv "$dst.tmp" "$dst"
      return 0
    fi
  else
    echo "[TTS] Erreur : curl ou wget requis pour télécharger les modèles Piper."
    return 1
  fi
  rm -f "$dst.tmp"
  if [[ "$optional" == "1" ]]; then
    echo "[TTS] Avertissement : téléchargement optionnel ignoré ($(basename "$dst"))."
    return 0
  fi
  echo "[TTS] Erreur : échec téléchargement $url"
  return 1
}

if [[ "$MODELS_ONLY" -eq 0 ]]; then
  cd "$MODEL_DIR"
  if [[ ! -d ".venv" ]]; then
    echo "[TTS] Création de l'environnement Python model/.venv..."
    python3 -m venv .venv
  fi
  # shellcheck disable=SC1091
  source .venv/bin/activate

  if ! command -v piper >/dev/null 2>&1; then
    echo "[TTS] Installation de piper-tts dans model/.venv..."
    pip install --upgrade pip >/dev/null
    pip install piper-tts
  else
    echo "[TTS] Binaire piper déjà disponible : $(command -v piper)"
  fi

  PIPER_BIN="$(command -v piper || true)"
  if [[ -n "$PIPER_BIN" && -f "$PIPER_BIN" ]]; then
    ln -sf "$PIPER_BIN" "$BIN_DIR/piper"
    echo "[TTS] Lien créé pour auto-détection VST3 : $BIN_DIR/piper -> $PIPER_BIN"
  fi
fi

HF_BASE="https://huggingface.co/rhasspy/piper-voices/resolve/main"

# Voix françaises (féminine claire + multi-locuteur + voix masculine pour sélection auto par prompt)
download_file "$HF_BASE/fr/fr_FR/siwis/medium/fr_FR-siwis-medium.onnx"      "$FR_DIR/fr_FR-siwis-medium.onnx"      0
download_file "$HF_BASE/fr/fr_FR/siwis/medium/fr_FR-siwis-medium.onnx.json" "$FR_DIR/fr_FR-siwis-medium.onnx.json" 0
download_file "$HF_BASE/fr/fr_FR/upmc/medium/fr_FR-upmc-medium.onnx"        "$FR_DIR/fr_FR-upmc-medium.onnx"        1
download_file "$HF_BASE/fr/fr_FR/upmc/medium/fr_FR-upmc-medium.onnx.json"   "$FR_DIR/fr_FR-upmc-medium.onnx.json"   1
download_file "$HF_BASE/fr/fr_FR/tom/medium/fr_FR-tom-medium.onnx"          "$FR_DIR/fr_FR-tom-medium.onnx"          1
download_file "$HF_BASE/fr/fr_FR/tom/medium/fr_FR-tom-medium.onnx.json"     "$FR_DIR/fr_FR-tom-medium.onnx.json"     1
download_file "$HF_BASE/fr/fr_FR/gilles/low/fr_FR-gilles-low.onnx"          "$FR_DIR/fr_FR-gilles-low.onnx"          1
download_file "$HF_BASE/fr/fr_FR/gilles/low/fr_FR-gilles-low.onnx.json"     "$FR_DIR/fr_FR-gilles-low.onnx.json"     1

# Voix anglaises (féminine US + masculine US + féminine UK + masculine grave)
download_file "$HF_BASE/en/en_US/lessac/medium/en_US-lessac-medium.onnx"      "$EN_DIR/en_US-lessac-medium.onnx"      0
download_file "$HF_BASE/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json" "$EN_DIR/en_US-lessac-medium.onnx.json" 0
download_file "$HF_BASE/en/en_US/ryan/medium/en_US-ryan-medium.onnx"          "$EN_DIR/en_US-ryan-medium.onnx"          1
download_file "$HF_BASE/en/en_US/ryan/medium/en_US-ryan-medium.onnx.json"     "$EN_DIR/en_US-ryan-medium.onnx.json"     1
download_file "$HF_BASE/en/en_GB/alba/medium/en_GB-alba-medium.onnx"          "$EN_DIR/en_GB-alba-medium.onnx"          1
download_file "$HF_BASE/en/en_GB/alba/medium/en_GB-alba-medium.onnx.json"     "$EN_DIR/en_GB-alba-medium.onnx.json"     1
download_file "$HF_BASE/en/en_US/amy/medium/en_US-amy-medium.onnx"            "$EN_DIR/en_US-amy-medium.onnx"            1
download_file "$HF_BASE/en/en_US/amy/medium/en_US-amy-medium.onnx.json"       "$EN_DIR/en_US-amy-medium.onnx.json"       1
download_file "$HF_BASE/en/en_US/kristin/medium/en_US-kristin-medium.onnx"    "$EN_DIR/en_US-kristin-medium.onnx"    1
download_file "$HF_BASE/en/en_US/kristin/medium/en_US-kristin-medium.onnx.json" "$EN_DIR/en_US-kristin-medium.onnx.json" 1
download_file "$HF_BASE/en/en_US/joe/medium/en_US-joe-medium.onnx"            "$EN_DIR/en_US-joe-medium.onnx"            1
download_file "$HF_BASE/en/en_US/joe/medium/en_US-joe-medium.onnx.json"       "$EN_DIR/en_US-joe-medium.onnx.json"       1

echo "[TTS] Modèles installés dans : $TTS_ROOT"
echo "  - FR : $(find "$FR_DIR" -maxdepth 1 -name '*.onnx' -printf '%f ' 2>/dev/null || ls "$FR_DIR"/*.onnx 2>/dev/null || true)"
echo "  - EN : $(find "$EN_DIR" -maxdepth 1 -name '*.onnx' -printf '%f ' 2>/dev/null || ls "$EN_DIR"/*.onnx 2>/dev/null || true)"

if [[ "$GEN_SAMPLES" -eq 1 ]]; then
  echo "[TTS] Génération de la banque de samples vocaux secs (${SAMPLES_PER_LANG} FR + ${SAMPLES_PER_LANG} EN)..."
  python3 "$MODEL_DIR/scripts/generate_vocal_samples.py" \
    --per-lang "$SAMPLES_PER_LANG" \
    --out-dir "$MODEL_DIR/data/raw_vocals" \
    --backend auto
fi

echo "[TTS] Terminé ! Le VST3 détectera automatiquement Piper (sélection auto homme/femme + multi-locuteurs) hors-ligne."
echo "[TTS] Prochaine étape pour entraîner l'IA vocale : ./train.sh"
