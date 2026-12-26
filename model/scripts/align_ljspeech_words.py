#!/usr/bin/env python3
"""Alignement forcé mot-à-mot sur LJSpeech-1.1 pour extraire des mots isolés étiquetés.

Moteurs supportés (--engine):
  - auto    : utilise MFA si disponible, sinon faster-whisper, sinon segmentation par vallées d'énergie.
  - mfa     : parse les fichiers Praat TextGrid produits par Montreal Forced Aligner.
  - whisper : aligne mot-à-mot avec timestamps faster-whisper (modèle local).
  - energy  : fallback déterministe hors-ligne (détection de pauses/vallées + répartition proportionnelle).
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import re
import shutil
import wave
from pathlib import Path
from typing import Any


def read_wav_mono(wav_path: Path) -> tuple[list[float], int]:
    with wave.open(str(wav_path), "rb") as wf:
        sr = wf.getframerate()
        n_ch = wf.getnchannels()
        sampwidth = wf.getsampwidth()
        n_frames = wf.getnframes()
        raw = wf.readframes(n_frames)

    if sampwidth != 2:
        raise ValueError(f"Format PCM non 16-bit non supporté sans soundfile : {wav_path}")

    import array

    arr = array.array("h")
    arr.frombytes(raw)
    if n_ch == 1:
        return [s / 32768.0 for s in arr], sr
    mono: list[float] = []
    for i in range(0, len(arr), n_ch):
        mono.append(sum(arr[i : i + n_ch]) / (32768.0 * n_ch))
    return mono, sr


def write_wav_mono16(out_path: Path, samples: list[float], sr: int) -> None:
    import array

    out_path.parent.mkdir(parents=True, exist_ok=True)
    pcm = array.array("h", [max(-32767, min(32767, int(round(s * 32767.0)))) for s in samples])
    with wave.open(str(out_path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(pcm.tobytes())


def tokenize_words(text: str) -> list[str]:
    clean = re.sub(r"[^a-zA-Z0-9'\- ]+", " ", text).lower()
    return [w for w in clean.split() if any(c.isalnum() for c in w)]


def parse_textgrid_words(tg_path: Path) -> list[tuple[str, float, float]]:
    """Parse minimal sans dépendance externe d'un Praat TextGrid (tier 'words')."""
    content = tg_path.read_text(encoding="utf-8", errors="ignore")
    tier_blocks = re.split(r"item \[\d+\]:", content)
    target = ""
    for blk in tier_blocks:
        if re.search(r'name\s*=\s*"words"', blk, re.IGNORECASE):
            target = blk
            break
    if not target:
        return []

    out: list[tuple[str, float, float]] = []
    for m in re.finditer(
        r"xmin\s*=\s*([0-9.]+)\s+xmax\s*=\s*([0-9.]+)\s+text\s*=\s*\"([^\"]*)\"",
        target,
    ):
        t0, t1, word = float(m.group(1)), float(m.group(2)), m.group(3).strip().lower()
        if word and word not in {"sp", "sil", "<eps>", "<unk>"} and t1 > t0 + 0.04:
            out.append((word, t0, t1))
    return out


def align_with_energy(samples: list[float], sr: int, transcript: str) -> list[tuple[str, float, float]]:
    words = tokenize_words(transcript)
    if not words or not samples:
        return []

    win = max(1, int(sr * 0.02))
    rms: list[float] = []
    for i in range(0, len(samples), win):
        seg = samples[i : i + win]
        rms.append(math.sqrt(sum(x * x for x in seg) / max(1, len(seg))))
    peak_rms = max(rms) if rms else 0.0
    if peak_rms < 1e-4:
        return []

    thr = peak_rms * 0.08
    first_idx = next((i for i, v in enumerate(rms) if v >= thr), 0)
    last_idx = max((i for i, v in enumerate(rms) if v >= thr), default=len(rms) - 1)
    t_start = first_idx * win / sr
    t_end = min(len(samples) / sr, (last_idx + 1) * win / sr)
    active_dur = max(0.08, t_end - t_start)

    # Poids proportionnel au nombre de caractères pour estimer la durée de chaque mot
    weights = [max(1.5, len(w) * 1.0) for w in words]
    w_sum = sum(weights)
    cursor = t_start
    result: list[tuple[str, float, float]] = []
    for w, wt in zip(words, weights):
        dur = active_dur * (wt / w_sum)
        result.append((w, cursor, cursor + dur))
        cursor += dur
    return result


def _resample_to_16k_float32(samples: list[float], sr: int) -> Any:
    import numpy as np

    arr = np.asarray(samples, dtype=np.float32)
    target_sr = 16000
    if sr == target_sr or arr.size == 0:
        return arr
    try:
        from scipy.signal import resample_poly

        g = math.gcd(int(sr), target_sr)
        return resample_poly(arr, target_sr // g, int(sr) // g).astype(np.float32, copy=False)
    except Exception:
        n_out = max(1, int(round(arr.size * target_sr / float(sr))))
        x_old = np.linspace(0.0, 1.0, num=arr.size, endpoint=False)
        x_new = np.linspace(0.0, 1.0, num=n_out, endpoint=False)
        return np.interp(x_new, x_old, arr).astype(np.float32)


def align_with_whisper(model: Any, samples: list[float], sr: int) -> list[tuple[str, float, float]]:
    # Pass raw 16 kHz float32 PCM directly to bypass PyAV's av.open(..., metadata_errors="ignore") issue on av>=14
    audio_16k = _resample_to_16k_float32(samples, sr)
    segments, _ = model.transcribe(audio_16k, language="en", word_timestamps=True, vad_filter=True)
    out: list[tuple[str, float, float]] = []
    for seg in segments:
        for word in getattr(seg, "words", None) or []:
            tok = re.sub(r"[^a-zA-Z0-9'\-]+", "", (word.word or "")).lower()
            if tok and word.end > word.start + 0.04:
                out.append((tok, float(word.start), float(word.end)))
    return out


def choose_engine(requested: str) -> str:
    if requested != "auto":
        return requested
    if shutil.which("mfa"):
        return "mfa"
    try:
        import faster_whisper  # noqa: F401

        return "whisper"
    except ImportError:
        return "energy"


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Extrait des mots isolés alignés depuis LJSpeech-1.1 (MFA / Whisper / Énergie)."
    )
    parser.add_argument(
        "--dataset-dir",
        type=Path,
        default=Path("model/data/vocals_en_female/LJSpeech-1.1"),
        help="Dossier racine contenant metadata.csv et wavs/.",
    )
    parser.add_argument(
        "--textgrid-dir",
        type=Path,
        default=Path("model/data/vocals_en_female/mfa_textgrids"),
        help="Dossier de fichiers .TextGrid générés par Montreal Forced Aligner.",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("model/data/vocals_en_female/aligned_words"),
        help="Dossier de sortie pour les WAV de mots isolés et le manifeste JSONL.",
    )
    parser.add_argument(
        "--engine",
        choices=["auto", "mfa", "whisper", "energy"],
        default="auto",
        help="Moteur d'alignement forcé.",
    )
    parser.add_argument("--whisper-model", default="base.en", help="Nom du modèle faster-whisper.")
    parser.add_argument("--max-utterances", type=int, default=2000, help="Nombre maximal de phrases à traiter.")
    parser.add_argument("--min-word-ms", type=int, default=90, help="Durée min d'un mot isolé (ms).")
    parser.add_argument("--max-word-ms", type=int, default=950, help="Durée max d'un mot isolé (ms).")
    parser.add_argument("--pad-ms", type=int, default=22, help="Marge avant/après chaque mot (ms).")
    args = parser.parse_args()

    meta_path = args.dataset_dir / "metadata.csv"
    wavs_dir = args.dataset_dir / "wavs"
    if not meta_path.is_file() or not wavs_dir.is_dir():
        raise SystemExit(
            f"[align_ljspeech_words] Dataset introuvable : {args.dataset_dir}\n"
            "Lancez d'abord : python3 model/scripts/download_en_female_vocals.py"
        )

    engine = choose_engine(args.engine)
    print(f"[align_ljspeech_words] Moteur actif : {engine}")

    whisper_model = None
    if engine == "whisper":
        from faster_whisper import WhisperModel  # type: ignore

        whisper_model = WhisperModel(args.whisper_model, device="auto", compute_type="int8")

    words_wav_dir = args.out_dir / "wavs"
    words_wav_dir.mkdir(parents=True, exist_ok=True)
    manifest_path = args.out_dir / "aligned_words_manifest.jsonl"
    piper_meta_path = args.out_dir / "metadata_piper_words.csv"

    exported = 0
    processed = 0
    with meta_path.open("r", encoding="utf-8") as mf, manifest_path.open("w", encoding="utf-8") as jf, piper_meta_path.open(
        "w", encoding="utf-8", newline=""
    ) as pf:
        reader = csv.reader(mf, delimiter="|")
        piper_writer = csv.writer(pf, delimiter="|")
        for row in reader:
            if processed >= args.max_utterances:
                break
            if len(row) < 2:
                continue
            utt_id = row[0].strip()
            transcript = (row[2] if len(row) >= 3 else row[1]).strip()
            wav_path = wavs_dir / f"{utt_id}.wav"
            if not wav_path.is_file():
                continue

            samples, sr = read_wav_mono(wav_path)
            if engine == "mfa":
                tg_path = args.textgrid_dir / f"{utt_id}.TextGrid"
                spans = parse_textgrid_words(tg_path) if tg_path.is_file() else []
            elif engine == "whisper":
                spans = align_with_whisper(whisper_model, samples, sr)
            else:
                spans = align_with_energy(samples, sr, transcript)

            pad_n = int(sr * (args.pad_ms / 1000.0))
            for idx, (word, t0, t1) in enumerate(spans):
                dur_ms = (t1 - t0) * 1000.0
                if dur_ms < args.min_word_ms or dur_ms > args.max_word_ms:
                    continue
                i0 = max(0, int(t0 * sr) - pad_n)
                i1 = min(len(samples), int(t1 * sr) + pad_n)
                clip = samples[i0:i1]
                if len(clip) < int(sr * 0.06):
                    continue

                peak = max(abs(x) for x in clip) or 1.0
                norm_clip = [x * (0.89 / peak) for x in clip]
                safe_word = re.sub(r"[^a-z0-9]+", "_", word).strip("_") or "word"
                clip_id = f"{utt_id}_{idx:02d}_{safe_word}"
                out_wav = words_wav_dir / f"{clip_id}.wav"
                write_wav_mono16(out_wav, norm_clip, sr)

                rec = {
                    "id": clip_id,
                    "source_utt": utt_id,
                    "word": word,
                    "text": word,
                    "lang": "en",
                    "gender": "female",
                    "engine": engine,
                    "start_s": round(t0, 4),
                    "end_s": round(t1, 4),
                    "duration_ms": int(round(len(norm_clip) * 1000.0 / sr)),
                    "file": str(out_wav),
                }
                jf.write(json.dumps(rec, ensure_ascii=False) + "\n")
                piper_writer.writerow([clip_id, word, word])
                exported += 1
            processed += 1
            if processed % 100 == 0 or processed == args.max_utterances:
                print(
                    f"[align_ljspeech_words] Progression : {processed}/{args.max_utterances} phrases "
                    f"({exported} mots extraits)...",
                    flush=True,
                )

    print(f"[align_ljspeech_words] Terminé : {processed} phrases -> {exported} mots isolés")
    print(f"  Manifeste : {manifest_path}")
    print(f"  Piper CSV : {piper_meta_path}")


if __name__ == "__main__":
    main()
