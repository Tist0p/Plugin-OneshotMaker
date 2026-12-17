"""
Générateur de dataset synthétique étiqueté (kicks one-shots 44.1 kHz PCM 24-bit)
permettant de tester immédiatement l'entraînement, l'export ONNX INT8 et
l'inférence C++ dans le VST3 avant même d'avoir collecté des milliers de
samples externes.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import numpy as np
import soundfile as sf
from tqdm import tqdm
from prompt_conditioning import GENRES

SAMPLE_RATE = 44100
FIXED_SAMPLES = int(1.20 * SAMPLE_RATE)

KEY_FREQS = [32.70, 34.65, 36.71, 38.89, 41.20, 43.65, 46.25, 49.00, 51.91, 55.00, 58.27, 61.74, 65.41]

PROMPT_RECIPES = [
    ("kick sec et precis avec attaque claquante snap", 0.55, 0.30, 0.55, 250.0, 28.0),
    ("kick gras et profond style 808 boomy sub", 0.85, 0.22, 0.25, 170.0, 56.0),
    ("kick industriel sature et agressif raw compresse", 0.78, 0.82, 0.75, 360.0, 68.0),
    ("kick chaud lo-fi vintage analogique doux vinyl", 0.65, 0.32, 0.18, 165.0, 34.0),
    ("kick club punchy 909 attaque tranchante studio", 0.68, 0.35, 0.62, 275.0, 36.0),
    ("kick techno warehouse rumble profond et sombre", 0.84, 0.48, 0.42, 230.0, 48.0),
    ("kick gabber hardcore uptempo distordu brillant", 0.80, 0.92, 0.82, 410.0, 74.0),
    ("kick acoustique bois creux naturel et propre", 0.58, 0.12, 0.48, 195.0, 24.0),
]


def synthesize_kick(
    rng: np.random.Generator,
    duration_ms: int,
    sub_hz: float,
    body_ratio: float,
    drive: float,
    click_gain: float,
    start_hz: float,
    pitch_decay_ms: float,
) -> np.ndarray:
    dur_sec = duration_ms / 1000.0
    n = int(dur_sec * SAMPLE_RATE)
    t = np.arange(n, dtype=np.float64) / SAMPLE_RATE

    pitch_tau = max(0.004, (pitch_decay_ms / 1000.0) / 3.2)
    body_tau = max(0.025, (dur_sec * body_ratio) / 2.6)

    inst_hz = sub_hz + (start_hz - sub_hz) * np.exp(-t / pitch_tau)
    phase = np.cumsum((2.0 * np.pi * inst_hz) / SAMPLE_RATE)
    body = np.sin(phase) + 0.14 * np.sin(phase * 2.0 + 0.12)
    env = np.exp(-t / body_tau)

    click_len = min(n, int(0.014 * SAMPLE_RATE))
    click = np.zeros(n, dtype=np.float64)
    if click_len > 0:
        tc = t[:click_len]
        noise = rng.uniform(-1.0, 1.0, size=click_len)
        click[:click_len] = noise * np.exp(-tc / 0.0028) * click_gain * 0.55

    sig = body * env + click
    if drive > 0.05:
        gain = 1.0 + drive * 5.5
        sig = np.tanh(sig * gain) / np.tanh(gain)

    fade = min(n, int(0.008 * SAMPLE_RATE))
    if fade > 0:
        sig[-fade:] *= np.linspace(1.0, 0.0, fade)

    peak = np.max(np.abs(sig))
    if peak > 1e-5:
        sig = (sig / peak) * 0.955

    padded = np.zeros(FIXED_SAMPLES, dtype=np.float32)
    copy_n = min(FIXED_SAMPLES, n)
    padded[:copy_n] = sig[:copy_n].astype(np.float32)
    return padded


def main() -> None:
    parser = argparse.ArgumentParser(description="Genere un dataset synthetique d'amorcage pour tester le pipeline ONNX")
    parser.add_argument("--count", type=int, default=400)
    parser.add_argument("--out-dir", type=Path, default=Path("data/processed_kicks"))
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    args = parser.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)
    args.manifest.parent.mkdir(parents=True, exist_ok=True)

    rng = np.random.default_rng(42)
    records = []

    for idx in tqdm(range(args.count), desc="Generation seed dataset"):
        genre = GENRES[idx % len(GENRES)]
        sub_hz = KEY_FREQS[idx % len(KEY_FREQS)]
        prompt_text, ratio, drive, click_g, start_hz, pitch_ms = PROMPT_RECIPES[idx % len(PROMPT_RECIPES)]

        dur_ms = int(rng.integers(240, 920))
        wav = synthesize_kick(
            rng=rng,
            duration_ms=dur_ms,
            sub_hz=sub_hz,
            body_ratio=float(np.clip(ratio + rng.normal(0.0, 0.05), 0.45, 0.90)),
            drive=float(np.clip(drive + rng.normal(0.0, 0.08), 0.05, 0.95)),
            click_gain=float(np.clip(click_g + rng.normal(0.0, 0.08), 0.05, 0.95)),
            start_hz=float(np.clip(start_hz + rng.normal(0.0, 20.0), 120.0, 420.0)),
            pitch_decay_ms=float(np.clip(pitch_ms + rng.normal(0.0, 5.0), 16.0, 120.0)),
        )

        file_path = args.out_dir / f"seed_kick_{idx:04d}.wav"
        sf.write(file_path, wav, SAMPLE_RATE, subtype="PCM_24")

        records.append({
            "file": str(file_path),
            "source_name": file_path.name,
            "duration_ms": dur_ms,
            "sub_hz": sub_hz,
            "genre": genre,
            "prompt": f"{prompt_text} {genre.lower()}",
            "category": "drums",
            "sound_type": "kick",
        })

    with args.manifest.open("w", encoding="utf-8") as f:
        for rec in records:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")

    print(f"Seed dataset genere : {len(records)} kicks dans {args.manifest}")


if __name__ == "__main__":
    main()
