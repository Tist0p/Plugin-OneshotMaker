#!/usr/bin/env python3
"""
Télécharge et prépare un grand dataset vocal 100 % anglais féminin (44.1 kHz mono,
clips secs 0.25–1.18 s, normalisés) avec transcriptions exactes conservées dans
`_metadata_vocals.jsonl` pour :
  1) Entraîner le modèle V3 dédié voix féminine anglaise (./train_vocal_en_female.sh)
  2) Préparer un manifeste texte/audio propre pour le futur fine-tuning TTS/VITS (V4)

Sources supportées (100 % publiques, sans login) :
  - ljspeech : Corpus studio humain LJSpeech-1.1 (13 100 phrases studio femme EN,
               domaine public, transcriptions exactes dans metadata.csv).
  - piper    : Multi-voix neuronales Piper EN féminines (lessac, alba, amy, kristin)
               pour générer rapidement des mots, chops et phrases courtes à
               transcription 100 % exacte.
  - both     : Combine LJSpeech-1.1 (prioritaire) + Piper EN féminin.

Usage :
  python scripts/download_en_female_vocals.py --source ljspeech --max-clips 2500
  python scripts/download_en_female_vocals.py --source piper --max-clips 1200
  python scripts/download_en_female_vocals.py --source both --max-clips 3000
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import os
import random
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path
from typing import Iterable

TARGET_SR = 44100
MAX_SAMPLES = 52920  # 1.20 s @ 44.1 kHz (taille fixe du générateur ONNX actuel)
MIN_CLIP_SEC = 0.26
MAX_CLIP_SEC = 1.18

LJSPEECH_URL = "https://data.keithito.com/data/speech/LJSpeech-1.1.tar.bz2"

HF_PIPER_BASE = "https://huggingface.co/rhasspy/piper-voices/resolve/main"
EN_FEMALE_PIPER_VOICES = [
    ("en_US-lessac-medium", "en/en_US/lessac/medium/en_US-lessac-medium"),
    ("en_GB-alba-medium", "en/en_GB/alba/medium/en_GB-alba-medium"),
    ("en_US-amy-medium", "en/en_US/amy/medium/en_US-amy-medium"),
    ("en_US-kristin-medium", "en/en_US/kristin/medium/en_US-kristin-medium"),
]

# Phrases courtes, mots et chops conçus pour tenir proprement sous 1.18 s (transcription exacte 100 %)
SHORT_EN_PHRASES = [
    "the cake is a lie",
    "are you ready",
    "feel the bass",
    "drop it now",
    "welcome back",
    "system online",
    "listen closely",
    "dont look back",
    "into the night",
    "turn it up",
    "hold on tight",
    "wake up now",
    "lose control",
    "break the silence",
    "follow the light",
    "deep inside",
    "fade to black",
    "hear my voice",
    "never stop",
    "run away",
    "close your eyes",
    "let it go",
    "stay with me",
    "out of time",
    "one more time",
    "ready or not",
    "all night long",
    "open your mind",
    "find the way",
    "shadow and light",
    "touch the sky",
    "wait for me",
    "say my name",
    "feel alive",
    "electric soul",
    "neon dreams",
    "ghost in the shell",
    "crystal clear",
    "silver rain",
    "quiet storm",
    "golden hour",
    "digital heart",
    "burning bright",
    "slow motion",
    "zero gravity",
    "secret code",
    "higher ground",
    "final call",
    "no escape",
    "sweet melody",
    "midnight echo",
    "frozen light",
    "come closer",
    "look at me",
    "move your body",
    "rise again",
    "dream with me",
    "remember this",
    "just breathe",
    "keep going",
    "right here",
    "right now",
    "over and over",
    "far away",
    "so real",
    "pure energy",
    "cold fire",
    "soft whisper",
    "dark horizon",
    "echoes fade",
    "alien signal",
    "signal lost",
    "power surge",
    "access granted",
    "mode active",
    "start the beat",
    "feel the pulse",
    "let me fly",
    "shine on",
    "never forget",
    "one", "two", "three", "four", "five", "six", "seven", "eight", "zero",
    "hello", "hey", "yeah", "oh", "ah", "uh", "yes", "no", "stop", "go",
    "wait", "now", "here", "there", "fire", "ice", "night", "light", "dark",
    "love", "hate", "dream", "time", "space", "echo", "shadow", "voice",
    "bass", "drop", "beat", "kick", "pulse", "wave", "flow", "glow", "rise",
    "fall", "fade", "burn", "free", "real", "pure", "deep", "high", "low",
    "soft", "loud", "fast", "slow", "wild", "calm", "cold", "warm", "bright",
    "ghost", "angel", "robot", "alien", "magic", "power", "future", "mirror",
    "whisper", "breath", "silence", "heaven", "horizon", "thunder", "crystal",
    "velocity", "frequency", "resonance", "harmony", "melody", "gravity",
    "eternity", "infinity", "memory", "mystery", "destiny", "symphony",
    "midnight", "sunrise", "starlight", "moonlight", "heartbeat", "heartbeat",
    "warning", "danger", "activate", "engage", "initiate", "override",
]

PROMPT_DESCRIPTORS_EN_FEMALE = [
    "female voice clear dry studio english",
    "soft woman vocal natural tone english",
    "crisp female speech close mic dry english",
    "warm expressive female voice studio english",
    "bright clear woman voice one-shot english",
    "intimate airy female vocal phrase english",
    "confident female narrator dry vocal english",
    "clean studio english female vocal chop",
]


def _import_audio_deps():
    try:
        import numpy as np  # type: ignore
        import soundfile as sf  # type: ignore
        return np, sf
    except ImportError as exc:
        print(
            "[EN-Female] Erreur : numpy et soundfile sont requis.\n"
            "  Activez model/.venv puis exécutez : pip install -r model/requirements.txt\n"
            f"  Détail : {exc}",
            file=sys.stderr,
        )
        raise SystemExit(1)


def _download_with_progress(url: str, dst: Path) -> bool:
    dst.parent.mkdir(parents=True, exist_ok=True)
    tmp = dst.with_suffix(dst.suffix + ".part")
    if dst.exists() and dst.stat().st_size > 1024:
        print(f"[EN-Female] Déjà téléchargé : {dst.name}")
        return True

    print(f"[EN-Female] Téléchargement : {url}")
    if shutil.which("curl"):
        res = subprocess.run(
            ["curl", "-fL", "--retry", "3", "--connect-timeout", "25", "-o", str(tmp), url],
            check=False,
        )
        if res.returncode == 0 and tmp.exists() and tmp.stat().st_size > 1024:
            tmp.replace(dst)
            return True
    try:
        req = urllib.request.Request(url, headers={"User-Agent": "OneShotForge-DatasetDownloader/1.0"})
        with urllib.request.urlopen(req, timeout=60) as resp, open(tmp, "wb") as out:
            total = int(resp.headers.get("Content-Length", "0") or 0)
            read = 0
            last_pct = -1
            while True:
                chunk = resp.read(1024 * 256)
                if not chunk:
                    break
                out.write(chunk)
                read += len(chunk)
                if total > 0:
                    pct = int(read * 100 / total)
                    if pct != last_pct and pct % 5 == 0:
                        last_pct = pct
                        print(f"  ... {pct}% ({read / (1024 * 1024):.1f} / {total / (1024 * 1024):.1f} Mo)", flush=True)
        if tmp.exists() and tmp.stat().st_size > 1024:
            tmp.replace(dst)
            return True
    except Exception as exc:
        print(f"[EN-Female] Échec téléchargement {url} : {exc}", file=sys.stderr)
    if tmp.exists():
        tmp.unlink(missing_ok=True)
    return False


def _resample_hermite(audio, src_sr: int, dst_sr: int, np):
    if src_sr == dst_sr or audio.size < 4:
        return audio.astype(np.float32, copy=False)
    ratio = float(src_sr) / float(dst_sr)
    out_len = max(1, int(round(audio.size / ratio)))
    pos = np.arange(out_len, dtype=np.float64) * ratio
    idx = np.floor(pos).astype(np.int64)
    t = (pos - idx).astype(np.float32)
    last = audio.size - 1
    p0 = audio[np.clip(idx - 1, 0, last)]
    p1 = audio[np.clip(idx, 0, last)]
    p2 = audio[np.clip(idx + 1, 0, last)]
    p3 = audio[np.clip(idx + 2, 0, last)]
    a0 = -0.5 * p0 + 1.5 * p1 - 1.5 * p2 + 0.5 * p3
    a1 = p0 - 2.5 * p1 + 2.0 * p2 - 0.5 * p3
    a2 = -0.5 * p0 + 0.5 * p2
    return (((a0 * t + a1) * t + a2) * t + p1).astype(np.float32)


def _trim_silence(audio, sr: int, np, thresh_db: float = -38.0):
    if audio.size == 0:
        return audio
    peak = float(np.max(np.abs(audio)))
    if peak < 1e-5:
        return audio[:0]
    thresh = peak * (10.0 ** (thresh_db / 20.0))
    idx = np.flatnonzero(np.abs(audio) >= thresh)
    if idx.size == 0:
        return audio[:0]
    pad_in = int(sr * 0.012)
    pad_out = int(sr * 0.032)
    lo = max(0, int(idx[0]) - pad_in)
    hi = min(audio.size, int(idx[-1]) + pad_out)
    return audio[lo:hi]


def _normalize_and_fade(audio, sr: int, np, target_peak_db: float = -0.7):
    x = audio.astype(np.float32, copy=True)
    if x.size == 0:
        return x
    x -= float(np.mean(x))
    fade_in = min(int(sr * 0.006), max(1, x.size // 12))
    fade_out = min(int(sr * 0.025), max(1, x.size // 8))
    if fade_in > 1:
        x[:fade_in] *= np.linspace(0.0, 1.0, fade_in, dtype=np.float32)
    if fade_out > 1:
        x[-fade_out:] *= np.linspace(1.0, 0.0, fade_out, dtype=np.float32)
    peak = float(np.max(np.abs(x)))
    if peak > 1e-5:
        gain = (10.0 ** (target_peak_db / 20.0)) / peak
        x *= gain
    return np.clip(x, -1.0, 1.0)


def _estimate_female_f0_hz(audio, sr: int, np) -> float:
    """Estimation légère de F0 (Hz) par autocorrélation sur une fenêtre centrale voisée."""
    win_len = min(audio.size, int(sr * 0.25))
    if win_len < 1024:
        return 220.0
    start = max(0, (audio.size - win_len) // 2)
    seg = audio[start : start + win_len].astype(np.float64)
    seg -= np.mean(seg)
    if float(np.std(seg)) < 1e-4:
        return 220.0
    # Décimation x4 pour rapidité CPU
    dec = seg[::4]
    dsr = sr / 4.0
    corr = np.correlate(dec, dec, mode="full")[dec.size - 1 :]
    lo = max(1, int(dsr / 340.0))  # 340 Hz max
    hi = min(corr.size - 1, int(dsr / 120.0))  # 120 Hz min
    if hi <= lo + 2:
        return 220.0
    peak_idx = int(np.argmax(corr[lo:hi])) + lo
    if peak_idx <= 0 or corr[peak_idx] <= 0.15 * corr[0]:
        return 220.0
    return float(round(max(120.0, min(340.0, dsr / peak_idx)), 1))


def _slice_clean_segments(audio, sr: int, np, max_segments: int = 3):
    """
    Découpe un enregistrement studio long en segments nets de 0.32–1.15 s
    en suivant les creux d'énergie (pauses naturelles / frontières de mots).
    """
    min_len = int(sr * MIN_CLIP_SEC)
    max_len = int(sr * MAX_CLIP_SEC)
    if audio.size <= max_len:
        return [(audio, "exact")] if audio.size >= min_len else []

    hop = int(sr * 0.015)
    win = int(sr * 0.030)
    n_frames = max(1, (audio.size - win) // hop)
    rms = np.empty(n_frames, dtype=np.float32)
    for i in range(n_frames):
        s = audio[i * hop : i * hop + win]
        rms[i] = float(np.sqrt(np.mean(s * s) + 1e-12))

    peak_rms = float(np.max(rms)) if n_frames > 0 else 0.0
    if peak_rms < 1e-4:
        return []
    silence_thr = peak_rms * 0.14

    segments = []
    pos = 0
    while pos + min_len < audio.size and len(segments) < max_segments:
        target_end = min(audio.size, pos + int(sr * 0.98))
        # Cherche le creux d'énergie le plus propre entre 0.42s et 1.15s
        search_lo = max(0, (pos + int(sr * 0.40)) // hop)
        search_hi = min(n_frames - 1, (min(audio.size, pos + max_len) - win) // hop)
        if search_hi > search_lo + 2:
            sub = rms[search_lo : search_hi + 1]
            min_i = int(np.argmin(sub))
            if sub[min_i] <= silence_thr * 1.6:
                cut = (search_lo + min_i) * hop + win // 2
            else:
                cut = target_end
        else:
            cut = target_end

        cut = min(audio.size, max(pos + min_len, cut))
        seg = _trim_silence(audio[pos:cut], sr, np)
        if seg.size >= min_len and seg.size <= max_len:
            if float(np.sqrt(np.mean(seg * seg) + 1e-12)) > 0.012:
                segments.append((seg, "partial_from_utterance"))
        pos = cut + int(sr * 0.025)
    return segments


def _ensure_ljspeech_extracted(downloads_dir: Path, keep_archive: bool) -> Path | None:
    dataset_dir = downloads_dir / "LJSpeech-1.1"
    if (dataset_dir / "metadata.csv").exists() and (dataset_dir / "wavs").is_dir():
        print(f"[EN-Female] LJSpeech-1.1 déjà présent : {dataset_dir}")
        return dataset_dir

    archive = downloads_dir / "LJSpeech-1.1.tar.bz2"
    if not archive.exists() or archive.stat().st_size < 100_000_000:
        if not _download_with_progress(LJSPEECH_URL, archive):
            return None

    print(f"[EN-Female] Extraction de {archive.name} (peut prendre 1–2 min)...")
    downloads_dir.mkdir(parents=True, exist_ok=True)
    with tarfile.open(archive, "r:bz2") as tf:
        members = tf.getmembers()
        safe_members = []
        root_resolved = downloads_dir.resolve()
        for m in members:
            target = (downloads_dir / m.name).resolve()
            if str(target).startswith(str(root_resolved)):
                safe_members.append(m)
        tf.extractall(downloads_dir, members=safe_members)

    if not keep_archive and archive.exists():
        archive.unlink(missing_ok=True)
        print("[EN-Female] Archive temporaire supprimée pour économiser le disque.")

    return dataset_dir if (dataset_dir / "metadata.csv").exists() else None


def collect_ljspeech(
    downloads_dir: Path,
    out_dir: Path,
    max_clips: int,
    keep_archive: bool,
    rng: random.Random,
    np,
    sf,
) -> list[dict]:
    lj_dir = _ensure_ljspeech_extracted(downloads_dir, keep_archive)
    if lj_dir is None:
        print("[EN-Female] Avertissement : LJSpeech-1.1 indisponible.")
        return []

    rows: list[tuple[str, str]] = []
    with open(lj_dir / "metadata.csv", "r", encoding="utf-8") as f:
        reader = csv.reader(f, delimiter="|")
        for row in reader:
            if len(row) >= 3 and row[0].strip() and row[2].strip():
                rows.append((row[0].strip(), row[2].strip()))
            elif len(row) >= 2 and row[0].strip() and row[1].strip():
                rows.append((row[0].strip(), row[1].strip()))

    rng.shuffle(rows)
    wavs_dir = lj_dir / "wavs"
    records: list[dict] = []
    idx = 0

    for utt_id, norm_text in rows:
        if len(records) >= max_clips:
            break
        wav_path = wavs_dir / f"{utt_id}.wav"
        if not wav_path.is_file():
            continue
        try:
            data, sr = sf.read(str(wav_path), dtype="float32")
        except Exception:
            continue
        if data.ndim > 1:
            data = data.mean(axis=-1)
        data = _trim_silence(data, int(sr), np)
        if data.size < int(sr * MIN_CLIP_SEC):
            continue

        segs = _slice_clean_segments(data, int(sr), np, max_segments=2)
        for seg_i, (seg, scope) in enumerate(segs):
            if len(records) >= max_clips:
                break
            y = _resample_hermite(seg, int(sr), TARGET_SR, np)
            y = _normalize_and_fade(y, TARGET_SR, np, target_peak_db=-0.7)
            if y.size < int(TARGET_SR * MIN_CLIP_SEC) or y.size > MAX_SAMPLES:
                continue

            dur_ms = int(round(y.size * 1000.0 / TARGET_SR))
            f0 = _estimate_female_f0_hz(y, TARGET_SR, np)
            fname = f"lj_en_f_{idx:05d}_{utt_id}_s{seg_i}.wav"
            dst_wav = out_dir / fname
            sf.write(str(dst_wav), y, TARGET_SR, subtype="PCM_16")

            desc = rng.choice(PROMPT_DESCRIPTORS_EN_FEMALE)
            # Le prompt conditionne le timbre/hauteur sans prétendre aligner les phonèmes dans le GAN
            pitch_tag = "high bright" if f0 > 245 else ("warm mid-low" if f0 < 195 else "natural")
            rec = {
                "file": fname,
                "text": norm_text if scope == "exact" else "",
                "full_text": norm_text,
                "transcript_scope": scope,
                "prompt": f"{desc} {pitch_tag} {f0:.0f}hz",
                "genre": "Pop / Vocal",
                "sound_type": "vocal_en",
                "gender": "female",
                "lang": "en",
                "duration_ms": dur_ms,
                "sub_hz": f0,
                "source": "ljspeech_1.1",
                "speaker": "lj_studio_female",
            }
            records.append(rec)
            idx += 1

        if len(records) > 0 and len(records) % 250 == 0:
            print(f"[EN-Female] LJSpeech : {len(records)}/{max_clips} clips préparés...", flush=True)

    print(f"[EN-Female] LJSpeech terminé : {len(records)} clips studio femme EN.")
    return records


def _find_or_download_piper_female_models(no_download: bool) -> list[tuple[str, Path]]:
    tts_en = Path.home() / "Documents" / "OneShotForge" / "models" / "tts" / "en"
    tts_en.mkdir(parents=True, exist_ok=True)
    found: list[tuple[str, Path]] = []
    for name, rel in EN_FEMALE_PIPER_VOICES:
        onnx_p = tts_en / f"{name}.onnx"
        json_p = tts_en / f"{name}.onnx.json"
        if not no_download:
            if not onnx_p.exists():
                _download_with_progress(f"{HF_PIPER_BASE}/{rel}.onnx", onnx_p)
            if not json_p.exists():
                _download_with_progress(f"{HF_PIPER_BASE}/{rel}.onnx.json", json_p)
        if onnx_p.is_file() and json_p.is_file():
            found.append((name, onnx_p))
    return found


def _read_num_speakers(onnx_path: Path) -> int:
    cfg = Path(str(onnx_path) + ".json")
    if not cfg.is_file():
        return 1
    try:
        data = json.loads(cfg.read_text(encoding="utf-8"))
        n = int(data.get("num_speakers", 1) or 1)
        return max(1, min(32, n))
    except Exception:
        return 1


def collect_piper_en_female(
    out_dir: Path,
    max_clips: int,
    no_download: bool,
    rng: random.Random,
    np,
    sf,
) -> list[dict]:
    piper_bin = shutil.which("piper")
    if not piper_bin:
        cand = Path.home() / "Documents" / "OneShotForge" / "models" / "tts" / "piper" / "piper"
        if cand.is_file() and os.access(cand, os.X_OK):
            piper_bin = str(cand)
    if not piper_bin:
        print("[EN-Female] Piper non trouvé : lancez ./setup_tts.sh ou pip install piper-tts.")
        return []

    models = _find_or_download_piper_female_models(no_download=no_download)
    if not models:
        print("[EN-Female] Aucun modèle Piper féminin EN disponible.")
        return []

    print(f"[EN-Female] Synthèse Piper multi-voix féminines EN ({len(models)} voix) -> {max_clips} clips...")
    records: list[dict] = []
    tmp_wav = out_dir / "_tmp_piper.wav"

    for i in range(max_clips):
        voice_name, model_path = models[i % len(models)]
        text = rng.choice(SHORT_EN_PHRASES)
        num_spk = _read_num_speakers(model_path)
        spk_id = rng.randrange(num_spk) if num_spk > 1 else 0
        length_scale = round(rng.uniform(0.80, 1.18), 3)
        noise_scale = round(rng.uniform(0.52, 0.78), 3)
        noise_w = round(rng.uniform(0.65, 0.88), 3)

        cmd = [
            piper_bin,
            "--model", str(model_path),
            "--output_file", str(tmp_wav),
            "--length_scale", str(length_scale),
            "--noise_scale", str(noise_scale),
            "--noise_w", str(noise_w),
        ]
        if num_spk > 1:
            cmd.extend(["--speaker", str(spk_id)])

        res = subprocess.run(cmd, input=text, text=True, capture_output=True, timeout=15, check=False)
        if res.returncode != 0 or not tmp_wav.is_file():
            continue

        try:
            data, sr = sf.read(str(tmp_wav), dtype="float32")
        except Exception:
            continue
        if data.ndim > 1:
            data = data.mean(axis=-1)
        data = _trim_silence(data, int(sr), np)
        if data.size < int(sr * 0.22):
            continue

        y = _resample_hermite(data, int(sr), TARGET_SR, np)
        if y.size > int(TARGET_SR * MAX_CLIP_SEC):
            # Garde l'attaque la plus propre pour rester <= 1.18 s
            y = y[: int(TARGET_SR * MAX_CLIP_SEC)]
            scope = "truncated_start"
        else:
            scope = "exact"

        y = _normalize_and_fade(y, TARGET_SR, np, target_peak_db=-0.7)
        if y.size < int(TARGET_SR * MIN_CLIP_SEC):
            continue

        dur_ms = int(round(y.size * 1000.0 / TARGET_SR))
        f0 = _estimate_female_f0_hz(y, TARGET_SR, np)
        fname = f"piper_en_f_{i:05d}_{voice_name.replace('-', '_')}.wav"
        sf.write(str(out_dir / fname), y, TARGET_SR, subtype="PCM_16")

        desc = rng.choice(PROMPT_DESCRIPTORS_EN_FEMALE)
        style_tag = "fast energetic" if length_scale < 0.90 else ("slow expressive" if length_scale > 1.08 else "natural")
        records.append({
            "file": fname,
            "text": text,
            "full_text": text,
            "transcript_scope": scope,
            "prompt": f"{desc} {style_tag} {voice_name.split('-')[1]} {f0:.0f}hz",
            "genre": "Pop / Vocal",
            "sound_type": "vocal_en",
            "gender": "female",
            "lang": "en",
            "duration_ms": dur_ms,
            "sub_hz": f0,
            "source": "piper_tts",
            "speaker": f"{voice_name}#s{spk_id}",
        })

        if (i + 1) % 100 == 0:
            print(f"[EN-Female] Piper : {len(records)}/{max_clips} clips générés...", flush=True)

    if tmp_wav.exists():
        tmp_wav.unlink(missing_ok=True)
    print(f"[EN-Female] Piper terminé : {len(records)} clips femme EN.")
    return records


def main() -> None:
    parser = argparse.ArgumentParser(description="Télécharge et prépare un grand dataset vocal 100% EN Female.")
    parser.add_argument(
        "--source",
        choices=["ljspeech", "piper", "both"],
        default="both",
        help="Source de voix féminines anglaises (défaut : both = LJSpeech-1.1 + Piper).",
    )
    parser.add_argument(
        "--max-clips",
        type=int,
        default=2500,
        help="Nombre cible total de WAV secs (défaut : 2500).",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=Path("data/raw_vocals/en_female"),
        help="Dossier de sortie des WAV + _metadata_vocals.jsonl.",
    )
    parser.add_argument(
        "--downloads-dir",
        type=Path,
        default=Path("data/downloads"),
        help="Cache de téléchargement pour LJSpeech-1.1.",
    )
    parser.add_argument("--keep-archive", action="store_true", help="Conserve l'archive .tar.bz2 après extraction.")
    parser.add_argument("--no-download-piper", action="store_true", help="Ne télécharge pas de modèles Piper manquants.")
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()

    np, sf = _import_audio_deps()
    rng = random.Random(args.seed)

    out_dir = args.out_dir
    out_dir.mkdir(parents=True, exist_ok=True)

    records: list[dict] = []
    if args.source == "ljspeech":
        records.extend(
            collect_ljspeech(args.downloads_dir, out_dir, args.max_clips, args.keep_archive, rng, np, sf)
        )
    elif args.source == "piper":
        records.extend(
            collect_piper_en_female(out_dir, args.max_clips, args.no_download_piper, rng, np, sf)
        )
    else:
        lj_quota = int(args.max_clips * 0.72)
        lj_recs = collect_ljspeech(args.downloads_dir, out_dir, lj_quota, args.keep_archive, rng, np, sf)
        records.extend(lj_recs)
        remaining = max(0, args.max_clips - len(records))
        if remaining > 0:
            records.extend(
                collect_piper_en_female(out_dir, remaining, args.no_download_piper, rng, np, sf)
            )

    if not records:
        print("[EN-Female] Erreur : aucun clip vocal généré.", file=sys.stderr)
        raise SystemExit(2)

    meta_path = out_dir / "_metadata_vocals.jsonl"
    meta_path.write_text(
        "\n".join(json.dumps(r, ensure_ascii=False) for r in records) + "\n",
        encoding="utf-8",
    )
    exact_count = sum(1 for r in records if r.get("transcript_scope") == "exact")
    print("=================================================================")
    print(f"[EN-Female] Dataset prêt : {len(records)} clips WAV 44.1 kHz dans {out_dir}")
    print(f"[EN-Female] Transcriptions complètes exactes : {exact_count}/{len(records)}")
    print(f"[EN-Female] Métadonnées : {meta_path}")
    print("=================================================================")


if __name__ == "__main__":
    main()
