#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
VENV_DIR="${ROOT_DIR}/model/.venv_tts"

echo "[OneShot Forge V4 TTS] Préparation de l'environnement dédié dans ${VENV_DIR}..."

if command -v apt-get >/dev/null 2>&1; then
  if ! command -v espeak-ng >/dev/null 2>&1 || ! command -v ffmpeg >/dev/null 2>&1; then
    echo "[OneShot Forge V4 TTS] Dépendances système recommandées : espeak-ng, ffmpeg"
    echo "  -> Installez si besoin : sudo apt-get install -y espeak-ng ffmpeg libsndfile1"
  fi
fi

python3 -m venv "${VENV_DIR}"
# shellcheck disable=SC1091
source "${VENV_DIR}/bin/activate"
pip install --upgrade pip wheel setuptools
pip install -r "${ROOT_DIR}/model/requirements_tts.txt"

python3 "${ROOT_DIR}/model/scripts/prepare_v4_tts_env.py" \
  --output-report "${ROOT_DIR}/model/data/v4_tts_env_report.json"

echo ""
echo "[OneShot Forge V4 TTS] Environnement prêt !"
echo "  Option haute précision alignement MFA (conda/mamba) :"
echo "    conda install -c conda-forge montreal-forced-aligner"
echo "    mfa model download acoustic english_us_arpa && mfa model download dictionary english_us_arpa"
echo "  Puis lancez : ./train_v4_tts.sh"
