#!/usr/bin/env python3
"""Diagnostic et préparation de l'environnement TTS V4 (VITS / Piper / Kokoro / MFA)."""

from __future__ import annotations

import argparse
import importlib.util
import json
import os
import platform
import shutil
import sys
from pathlib import Path


def has_module(name: str) -> bool:
    return importlib.util.find_spec(name) is not None


def detect_gpu() -> dict[str, object]:
    if not has_module("torch"):
        return {"torch_installed": False, "cuda": False, "mps": False, "device": "cpu"}
    try:
        import torch  # type: ignore

        cuda_ok = bool(torch.cuda.is_available())
        mps_ok = bool(getattr(torch.backends, "mps", None) and torch.backends.mps.is_available())
        device = "cuda" if cuda_ok else ("mps" if mps_ok else "cpu")
        info: dict[str, object] = {
            "torch_installed": True,
            "torch_version": torch.__version__,
            "cuda": cuda_ok,
            "mps": mps_ok,
            "device": device,
        }
        if cuda_ok:
            info["gpu_name"] = torch.cuda.get_device_name(0)
        return info
    except Exception as exc:  # pragma: no cover
        return {"torch_installed": True, "cuda": False, "mps": False, "device": "cpu", "error": str(exc)}


def main() -> None:
    parser = argparse.ArgumentParser(description="Prépare et vérifie l'environnement V4 TTS (VITS/Piper/Kokoro/MFA).")
    parser.add_argument(
        "--output-report",
        type=Path,
        default=Path("model/data/v4_tts_env_report.json"),
        help="Chemin du rapport JSON d'environnement.",
    )
    parser.add_argument(
        "--dataset-dir",
        type=Path,
        default=Path("model/data/vocals_en_female/LJSpeech-1.1"),
        help="Dossier LJSpeech attendu pour l'alignement forcé.",
    )
    args = parser.parse_args()

    binaries = {
        "python3": shutil.which("python3"),
        "espeak-ng": shutil.which("espeak-ng") or shutil.which("espeak"),
        "ffmpeg": shutil.which("ffmpeg"),
        "piper": shutil.which("piper"),
        "mfa": shutil.which("mfa"),
        "cmake": shutil.which("cmake"),
    }

    modules = {
        m: has_module(m)
        for m in [
            "numpy",
            "scipy",
            "soundfile",
            "librosa",
            "torch",
            "torchaudio",
            "onnx",
            "onnxruntime",
            "phonemizer",
            "piper",
            "faster_whisper",
            "kokoro",
        ]
    }

    lj_meta = args.dataset_dir / "metadata.csv"
    lj_wavs = args.dataset_dir / "wavs"
    wav_count = len(list(lj_wavs.glob("*.wav"))) if lj_wavs.is_dir() else 0

    report = {
        "platform": platform.platform(),
        "python": sys.version.split()[0],
        "cpu_count": os.cpu_count() or 1,
        "binaries": binaries,
        "modules": modules,
        "compute": detect_gpu(),
        "dataset": {
            "path": str(args.dataset_dir),
            "metadata_exists": lj_meta.is_file(),
            "wav_count": wav_count,
        },
        "recommended_alignment_engine": (
            "mfa" if binaries["mfa"] else ("whisper" if modules["faster_whisper"] else "energy")
        ),
        "recommended_tts_backend": (
            "piper-finetune" if modules["torch"] and (binaries["piper"] or modules["piper"]) else "train-lite-vits"
        ),
    }

    args.output_report.parent.mkdir(parents=True, exist_ok=True)
    args.output_report.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print(f"[V4 TTS Env] Rapport écrit : {args.output_report}")
    print(f"  - Device         : {report['compute']['device']}")
    print(f"  - Alignement     : {report['recommended_alignment_engine']}")
    print(f"  - Backend TTS    : {report['recommended_tts_backend']}")
    print(f"  - LJSpeech WAVs  : {wav_count}")
    if not binaries["espeak-ng"]:
        print("  ! espeak-ng absent (recommandé : sudo apt install espeak-ng)")


if __name__ == "__main__":
    main()
