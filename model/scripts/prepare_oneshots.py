"""
Préparation et nettoyage strict de samples ONE-SHOT pour l'entraînement audio local.
Exclut automatiquement les boucles (> max_duration_sec), aligne l'attaque transitoire,
normalise à -0.3 dBFS en 44.1 kHz et génère un manifest JSONL avec fréquence sub
et tags textuels dérivés des noms de fichiers.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import librosa
import numpy as np
import soundfile as sf
from tqdm import tqdm

TARGET_SR = 44100
MAX_DURATION_SEC = 1.25
MIN_DURATION_SEC = 0.08
TARGET_PEAK_LINEAR = 10 ** (-0.3 / 20.0)

TAG_HINTS = [
    "techno", "trap", "house", "hardstyle", "raw", "dnb", "lofi", "boombap",
    "808", "sub", "punchy", "tight", "dry", "distorted", "warm", "analog", "click",
]


def estimate_sub_frequency(y: np.ndarray, sr: int) -> float:
    """Estime la fréquence fondamentale du corps du kick (entre 30 Hz et 90 Hz)."""
    tail_start = int(0.04 * sr)
    tail_end = min(len(y), int(0.28 * sr))
    segment = y[tail_start:tail_end] if tail_end > tail_start + 512 else y
    if len(segment) < 512:
        return 50.0

    spectrum = np.abs(np.fft.rfft(segment * np.hanning(len(segment)), n=16384))
    freqs = np.fft.rfftfreq(16384, d=1.0 / sr)
    mask = (freqs >= 30.0) & (freqs <= 90.0)
    if not np.any(mask):
        return 50.0
    peak_idx = int(np.argmax(spectrum[mask]))
    return round(float(freqs[mask][peak_idx]), 2)


def infer_prompt_from_path(src_path: Path) -> tuple[str, str]:
    lower = " ".join(src_path.parts).lower()
    matched = [t for t in TAG_HINTS if t in lower]
    genre = "Techno"
    if any(t in lower for t in ("trap", "808")):
        genre = "Trap / Hip-Hop"
    elif "house" in lower:
        genre = "House"
    elif any(t in lower for t in ("hardstyle", "raw")):
        genre = "Hardstyle / Raw"
    elif any(t in lower for t in ("lofi", "boombap")):
        genre = "Boom Bap / Lo-Fi"

    prompt = " ".join(matched) if matched else "kick one-shot punchy"
    return prompt, genre


def process_file(src_path: Path, out_dir: Path) -> dict | None:
    try:
        y, _ = librosa.load(src_path, sr=TARGET_SR, mono=True)
    except Exception:
        return None

    y_trimmed, _ = librosa.effects.trim(y, top_db=42)
    duration_sec = len(y_trimmed) / TARGET_SR

    if duration_sec < MIN_DURATION_SEC or duration_sec > MAX_DURATION_SEC:
        return None

    fade_len = min(int(0.008 * TARGET_SR), len(y_trimmed))
    if fade_len > 0:
        y_trimmed[-fade_len:] *= np.linspace(1.0, 0.0, fade_len)

    peak = float(np.max(np.abs(y_trimmed)))
    if peak < 1e-4:
        return None
    y_norm = (y_trimmed / peak) * TARGET_PEAK_LINEAR

    target_samples = int(1.20 * TARGET_SR)
    if len(y_norm) < target_samples:
        y_fixed = np.pad(y_norm, (0, target_samples - len(y_norm)))
    else:
        y_fixed = y_norm[:target_samples]

    out_path = out_dir / f"{src_path.stem}.wav"
    sf.write(out_path, y_fixed.astype(np.float32), TARGET_SR, subtype="PCM_24")

    sub_hz = estimate_sub_frequency(y_trimmed, TARGET_SR)
    prompt, genre = infer_prompt_from_path(src_path)
    return {
        "file": str(out_path),
        "source_name": src_path.name,
        "duration_ms": int(round(duration_sec * 1000)),
        "sub_hz": sub_hz,
        "genre": genre,
        "prompt": prompt,
        "category": "drums",
        "sound_type": "kick",
    }


def main() -> None:
    parser = argparse.ArgumentParser(description="Nettoyage dataset One-Shot Kick")
    parser.add_argument("--input-dir", type=Path, required=True, help="Dossier source des samples bruts")
    parser.add_argument("--output-dir", type=Path, default=Path("data/processed_kicks"))
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    args = parser.parse_args()

    args.output_dir.mkdir(parents=True, exist_ok=True)
    args.manifest.parent.mkdir(parents=True, exist_ok=True)

    exts = {".wav", ".aif", ".aiff", ".flac", ".mp3"}
    files = [p for p in args.input_dir.rglob("*") if p.suffix.lower() in exts]

    records = []
    for path in tqdm(files, desc="Traitement one-shots"):
        rec = process_file(path, args.output_dir)
        if rec is not None:
            records.append(rec)

    with args.manifest.open("w", encoding="utf-8") as f:
        for rec in records:
            f.write(json.dumps(rec, ensure_ascii=False) + "\n")

    print(f"Terminé : {len(records)} one-shots valides écrits dans {args.manifest}")


if __name__ == "__main__":
    main()
