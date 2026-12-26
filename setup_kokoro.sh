#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VENV_DIR="${ROOT_DIR}/model/.venv_kokoro"
KOKORO_DIR="${HOME}/Documents/OneShotForge/models/kokoro"
SCRIPT_DEST_DIR="${HOME}/Documents/OneShotForge/scripts"
USE_INT8=0

for arg in "$@"; do
  case "$arg" in
    --int8) USE_INT8=1 ;;
    -h|--help)
      echo "Usage: ./setup_kokoro.sh [--int8]"
      echo "  Télécharge Kokoro-82M ONNX (Apache 2.0, ultra-naturel sur CPU) pour OneShot Forge VST3."
      echo "  --int8  Utilise kokoro-v1.0.int8.onnx (~88 Mo) au lieu de kokoro-v1.0.onnx (~326 Mo)."
      exit 0
      ;;
  esac
done

echo "=== [OneShot Forge] Installation Kokoro-82M ONNX (Voix Studio Hors-Ligne) ==="

if command -v apt-get >/dev/null 2>&1 && ! command -v espeak-ng >/dev/null 2>&1; then
  echo "[kokoro] Recommandé : espeak-ng (phonémisation anglaise/française hors-ligne)."
  echo "  -> sudo apt-get install -y espeak-ng libsndfile1"
fi

# 1. Environnement Python isolé (uv Python 3.12 en priorité)
if [[ -d "${VENV_DIR}" && ! -f "${VENV_DIR}/bin/activate" ]]; then
  rm -rf "${VENV_DIR}"
fi

if command -v uv >/dev/null 2>&1; then
  echo "[kokoro] Création/mise à jour de ${VENV_DIR} via uv (Python 3.12)..."
  [[ -f "${VENV_DIR}/bin/activate" ]] || uv venv --python 3.12 "${VENV_DIR}" || uv venv "${VENV_DIR}"
  uv pip install --python "${VENV_DIR}/bin/python" kokoro-onnx soundfile numpy scipy
else
  PY_BIN="python3"
  for candidate in python3.12 python3.11 python3.13 python3; do
    if command -v "${candidate}" >/dev/null 2>&1; then
      PY_BIN="${candidate}"
      break
    fi
  done
  [[ -f "${VENV_DIR}/bin/activate" ]] || "${PY_BIN}" -m venv "${VENV_DIR}"
  # shellcheck disable=SC1091
  source "${VENV_DIR}/bin/activate"
  pip install --upgrade pip
  pip install kokoro-onnx soundfile numpy scipy
fi

# 2. Téléchargement des poids officiels Apache 2.0 (v1.0)
mkdir -p "${KOKORO_DIR}" "${SCRIPT_DEST_DIR}" "${HOME}/Documents/OneShotForge/cache/kokoro"

if [[ "${USE_INT8}" -eq 1 ]]; then
  MODEL_FILE="kokoro-v1.0.int8.onnx"
else
  MODEL_FILE="kokoro-v1.0.onnx"
fi
VOICES_FILE="voices-v1.0.bin"
BASE_URL="https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0"

download_if_missing() {
  local filename="$1"
  local dest="${KOKORO_DIR}/${filename}"
  if [[ -s "${dest}" ]]; then
    echo "[kokoro] Déjà présent : ${dest}"
    return
  fi
  echo "[kokoro] Téléchargement : ${filename}..."
  curl -fL --retry 3 --progress-bar -o "${dest}.part" "${BASE_URL}/${filename}"
  mv "${dest}.part" "${dest}"
}

download_if_missing "${MODEL_FILE}"
download_if_missing "${VOICES_FILE}"

# 3. Copie du script synthèse + pointeur vers l'interpréteur venv pour le VST3 dans FL Studio
cp -f "${ROOT_DIR}/model/scripts/kokoro_synthesize.py" "${SCRIPT_DEST_DIR}/kokoro_synthesize.py"
chmod +x "${SCRIPT_DEST_DIR}/kokoro_synthesize.py"
printf "%s\n" "${VENV_DIR}/bin/python" > "${KOKORO_DIR}/python_bin.txt"

# 4. Test audio réel immédiat (voix féminine anglaise blendée)
SMOKE_WAV="${HOME}/Documents/OneShotForge/cache/kokoro_smoke_test.wav"
echo "[kokoro] Test de synthèse voix féminine anglaise blendée (af_heart + af_bella)..."
"${VENV_DIR}/bin/python" "${SCRIPT_DEST_DIR}/kokoro_synthesize.py" \
  --model "${KOKORO_DIR}/${MODEL_FILE}" \
  --voices "${KOKORO_DIR}/${VOICES_FILE}" \
  --lang en-us \
  --gender female \
  --style default \
  --seed 0 \
  --text "The cake is a lie." \
  --output "${SMOKE_WAV}"

echo ""
echo "=== [OneShot Forge] Kokoro-82M prêt ! ==="
echo "  Modèle   : ${KOKORO_DIR}/${MODEL_FILE}"
echo "  Voix     : ${KOKORO_DIR}/${VOICES_FILE}"
echo "  Script   : ${SCRIPT_DEST_DIR}/kokoro_synthesize.py"
echo "  Échantillon test : ${SMOKE_WAV}"
echo "  Écoutez-le avec : aplay \"${SMOKE_WAV}\"  (ou mpv / vlc)"
echo "  Puis recompilez le VST3 : ./compile.sh"
