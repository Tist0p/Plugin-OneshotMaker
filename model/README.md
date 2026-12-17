# Modèle Audio Génératif Local (`model/`)

Pipeline Python dédié à la préparation de one-shots, à l'entraînement du modèle génératif et à l'export **ONNX** quantifié pour l'inférence C++ sans API dans `plugin-vst3/`. Périmètre produit : Kick en V.0 ; Kick, Snare, Hi-Hat, OpenHat et Tom en V.1 ; Synth, Vocal et Bass en V.2.

## Étapes du pipeline

1. **Préparation & nettoyage strict One-Shot** (`scripts/prepare_oneshots.py`) :
   - Filtre les boucles ou morceaux (> 1.25 s) pour garantir uniquement des **one-shots**.
   - Découpe le silence initial (alignement sur l'attaque transitoire), normalise à `-0.3 dBFS` en `44.1 kHz` mono, estime la fondamentale sub (`Hz`) et génère `data/manifest.jsonl`.
2. **Entraînement / Fine-tuning** (`scripts/train_kick_model.py`) :
   - Entraîne le décodeur génératif conditionné par `[embedding texte, genre, durée cible, fréquence sub verrouillée]`.
3. **Export & Quantification ONNX** (`scripts/export_onnx.py`) :
   - Exporte le modèle en `.onnx` puis applique une quantification dynamique INT8 afin de réduire le poids disque et accélérer l'inférence CPU dans FL Studio.

## Installation

```bash
cd model
python -m venv .venv
source .venv/bin/activate
pip install -r requirements.txt
```
