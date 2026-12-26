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

# Nettoie un venv partiellement créé lors d'un échec précédent (ensurepip absent)
if [[ -d "${VENV_DIR}" && ! -f "${VENV_DIR}/bin/activate" ]]; then
  echo "[OneShot Forge V4 TTS] Suppression d'un venv incomplet existant..."
  rm -rf "${VENV_DIR}"
fi

USE_UV=0
if command -v uv >/dev/null 2>&1; then
  USE_UV=1
  echo "[OneShot Forge V4 TTS] 'uv' détecté — création d'un venv Python 3.12 (roues PyTorch/TTS compatibles)..."
  if [[ ! -f "${VENV_DIR}/bin/activate" ]]; then
    uv venv --python 3.12 "${VENV_DIR}" || uv venv "${VENV_DIR}"
  fi
  uv pip install --python "${VENV_DIR}/bin/python" -r "${ROOT_DIR}/model/requirements_tts.txt"
else
  PY_BIN="python3"
  for candidate in python3.12 python3.11 python3.13 python3; do
    if command -v "${candidate}" >/dev/null 2>&1; then
      PY_BIN="${candidate}"
      break
    fi
  done
  if [[ ! -f "${VENV_DIR}/bin/activate" ]]; then
    if ! "${PY_BIN}" -m venv "${VENV_DIR}"; then
      echo "[OneShot Forge V4 TTS] Échec de création du venv avec ${PY_BIN}."
      echo "  -> Installez python3-venv : sudo apt install -y python3-venv python3.14-venv"
      echo "  -> Ou installez uv (recommandé pour Python 3.12) : curl -LsSf https://astral.sh/uv/install.sh | sh"
      exit 1
    fi
  fi
  # shellcheck disable=SC1091
  source "${VENV_DIR}/bin/activate"
  pip install --upgrade pip wheel setuptools
  pip install -r "${ROOT_DIR}/model/requirements_tts.txt"
fi

# shellcheck disable=SC1091
source "${VENV_DIR}/bin/activate"
python3 "${ROOT_DIR}/model/scripts/prepare_v4_tts_env.py" \
  --output-report "${ROOT_DIR}/model/data/v4_tts_env_report.json"

echo ""
echo "[OneShot Forge V4 TTS] Environnement prêt !"
if [[ "${USE_UV}" -eq 1 ]]; then
  echo "  (Créé via uv dans ${VENV_DIR})"
fi
echo "  Option haute précision alignement MFA (conda/mamba) :"
echo "    conda install -c conda-forge montreal-forced-aligner"
echo "    mfa model download acoustic english_us_arpa && mfa model download dictionary english_us_arpa"
echo "  Puis lancez : ./train_v4_tts.sh"
