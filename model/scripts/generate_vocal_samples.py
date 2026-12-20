#!/usr/bin/env python3
"""
Génère une banque importante de samples vocaux SECS (FR + EN, 44.1 kHz mono)
dans model/data/raw_vocals/{en,fr}/ pour entraîner OneShot Forge V3 via ./train.sh.

Backends supportés (--backend auto par défaut) :
  1. piper   : TTS neuronal local Piper ONNX (qualité vocale humaine/organique, hors-ligne)
  2. espeak  : Repli local espeak-ng / espeak si installé
  3. formant : Repli pur stdlib Python (wave + struct + math, aucune dépendance requise)

Usage :
  python model/scripts/generate_vocal_samples.py --per-lang 180
  python model/scripts/generate_vocal_samples.py --per-lang 240 --backend piper
"""

from __future__ import annotations

import argparse
import json
import math
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path
from typing import List, Optional, Tuple

TARGET_SR = 44100
MAX_SEC = 1.18

ENGLISH_BANK: List[str] = [
    # Phrases signatures & club one-shots
    "the cake is a lie",
    "drop the bass",
    "are you ready",
    "feel the rhythm",
    "turn it up",
    "let it go",
    "move your body",
    "lose control",
    "watch the drop",
    "take it higher",
    "in the dark",
    "wake up now",
    "here we go",
    "all night long",
    "feel the heat",
    "keep it moving",
    "never stop",
    "break it down",
    "system online",
    "alien finisher",
    "welcome back",
    "power up",
    "shut it down",
    "no way back",
    "hold on tight",
    "close your eyes",
    "hear the echo",
    "open your mind",
    "into the void",
    "we are free",
    "don't look back",
    "feel alive",
    "chase the light",
    "stay with me",
    "run away",
    "time is up",
    "press play",
    "bassline ready",
    "sound check",
    "full power",
    "deep inside",
    "fade to black",
    "out of space",
    "signal lost",
    "access denied",
    "mode active",
    "sub pressure",
    "low frequency",
    "after midnight",
    "future sound",
    # Mots simples, chops & ad-libs secs
    "yeah",
    "hey",
    "yo",
    "oh",
    "ah",
    "go",
    "now",
    "stop",
    "drop",
    "bass",
    "fire",
    "night",
    "light",
    "dark",
    "dream",
    "ghost",
    "shadow",
    "echo",
    "pulse",
    "wave",
    "void",
    "space",
    "time",
    "mind",
    "soul",
    "heart",
    "voice",
    "sound",
    "music",
    "beat",
    "kick",
    "sub",
    "boom",
    "wait",
    "listen",
    "breathe",
    "dance",
    "jump",
    "rise",
    "fall",
    "ready",
    "again",
    "forever",
    "energy",
    "electric",
    "digital",
    "cosmic",
    "future",
    "machine",
    "robot",
    "alien",
    "one",
    "two",
    "three",
    "four",
    "zero",
    "alpha",
    "omega",
    "okay",
    "alright",
    "freeze",
    "ignite",
    "release",
    "danger",
    "warning",
    "control",
    "silence",
    "thunder",
    "crystal",
    "mirror",
]

FRENCH_BANK: List[str] = [
    # Phrases signatures & one-shots FR
    "le gâteau est un mensonge",
    "lâche la basse",
    "tu es prêt",
    "sens le rythme",
    "monte le son",
    "laisse aller",
    "bouge ton corps",
    "perds le contrôle",
    "plus haut encore",
    "dans la nuit",
    "réveille toi",
    "c'est parti",
    "toute la nuit",
    "ne t'arrête pas",
    "système actif",
    "bienvenue ici",
    "pleine puissance",
    "plus de retour",
    "ferme les yeux",
    "écoute l'écho",
    "ouvre ton esprit",
    "dans le vide",
    "nous sommes libres",
    "reste avec moi",
    "le temps passe",
    "signal perdu",
    "accès refusé",
    "basse profonde",
    "après minuit",
    "son du futur",
    "bonjour à tous",
    "tout va bien",
    "il est tard",
    "viens par là",
    "regarde moi",
    "garde le cap",
    "en silence",
    "sous la pluie",
    "sans limite",
    "tout recommence",
    "entre en jeu",
    "coupe le son",
    "mode actif",
    "onde pure",
    "voix sèche",
    "fréquence basse",
    "lumière froide",
    "ombre noire",
    "rêve lucide",
    "énergie brute",
    # Mots simples, chops & ad-libs secs
    "oui",
    "non",
    "hey",
    "yo",
    "oh",
    "ah",
    "allez",
    "stop",
    "maintenant",
    "basse",
    "feu",
    "nuit",
    "jour",
    "ombre",
    "rêve",
    "écho",
    "voix",
    "son",
    "rythme",
    "temps",
    "coeur",
    "âme",
    "esprit",
    "vide",
    "espace",
    "futur",
    "machine",
    "robot",
    "libre",
    "prêt",
    "encore",
    "jamais",
    "toujours",
    "ici",
    "écoute",
    "respire",
    "danse",
    "saute",
    "monte",
    "tombe",
    "silence",
    "alerte",
    "danger",
    "contrôle",
    "puissance",
    "lumière",
    "cristal",
    "miroir",
    "tonnerre",
    "chaleur",
    "froid",
    "onde",
    "choc",
    "bruit",
    "un",
    "deux",
    "trois",
    "quatre",
    "zéro",
    "salut",
    "merci",
    "viens",
    "reste",
    "pars",
    "regarde",
    "parle",
    "chante",
    "crie",
    "souffle",
    "calme",
]


def find_piper_binary() -> Optional[Path]:
    env_bin = os.environ.get("OSF_PIPER_BIN", "").strip()
    if env_bin:
        p = Path(env_bin)
        if p.is_file():
            return p

    exe_name = "piper.exe" if os.name == "nt" else "piper"
    script_dir = Path(__file__).resolve().parent
    repo_root = script_dir.parent.parent
    candidates = [
        repo_root / "model" / ".venv" / "bin" / exe_name,
        repo_root / "model" / ".venv" / "Scripts" / exe_name,
        Path.home() / "Documents" / "OneShotForge" / "models" / "tts" / "piper" / exe_name,
        Path.home() / "Documents" / "OneShotForge" / "models" / "tts" / exe_name,
        Path.home() / ".local" / "bin" / exe_name,
    ]
    for c in candidates:
        if c.is_file():
            return c

    which_bin = shutil.which("piper")
    return Path(which_bin) if which_bin else None


def find_piper_models(lang: str) -> List[Path]:
    env_key = "OSF_PIPER_FR_MODEL" if lang == "fr" else "OSF_PIPER_EN_MODEL"
    env_model = os.environ.get(env_key, "").strip()
    models: List[Path] = []
    if env_model:
        p = Path(env_model)
        if p.is_file() and Path(str(p) + ".json").is_file():
            models.append(p)

    tts_root = Path.home() / "Documents" / "OneShotForge" / "models" / "tts"
    lang_dir = tts_root / lang
    if lang_dir.is_dir():
        for f in sorted(lang_dir.glob("*.onnx")):
            if Path(str(f) + ".json").is_file() and f not in models:
                models.append(f)

    if not models and tts_root.is_dir():
        prefix = "fr_" if lang == "fr" else "en_"
        for f in sorted(tts_root.glob(f"{prefix}*.onnx")):
            if Path(str(f) + ".json").is_file() and f not in models:
                models.append(f)

    return models


def find_espeak_binary() -> Optional[Path]:
    for name in ("espeak-ng", "espeak"):
        found = shutil.which(name)
        if found:
            return Path(found)
    return None


def read_wav_mono_float(wav_path: Path) -> Tuple[List[float], int]:
    with wave.open(str(wav_path), "rb") as wf:
        n_ch = wf.getnchannels()
        sampwidth = wf.getsampwidth()
        sr = wf.getframerate()
        n_frames = wf.getnframes()
        raw = wf.readframes(n_frames)

    if n_frames == 0 or sr <= 0:
        return [], TARGET_SR

    if sampwidth == 2:
        total = n_frames * n_ch
        ints = struct.unpack(f"<{total}h", raw)
        scale = 1.0 / 32768.0
        samples = [v * scale for v in ints]
    elif sampwidth == 1:
        samples = [(b - 128) / 128.0 for b in raw]
    elif sampwidth == 3:
        samples = []
        step = 3
        for i in range(0, len(raw) - 2, step):
            val = raw[i] | (raw[i + 1] << 8) | (raw[i + 2] << 16)
            if val & 0x800000:
                val -= 0x1000000
            samples.append(val / 8388608.0)
    elif sampwidth == 4:
        total = n_frames * n_ch
        ints = struct.unpack(f"<{total}i", raw)
        scale = 1.0 / 2147483648.0
        samples = [v * scale for v in ints]
    else:
        return [], sr

    if n_ch > 1:
        mono = []
        inv_ch = 1.0 / float(n_ch)
        for i in range(0, len(samples), n_ch):
            mono.append(sum(samples[i : i + n_ch]) * inv_ch)
        return mono, sr
    return samples, sr


def resample_linear(samples: List[float], src_sr: int, dst_sr: int, pitch_ratio: float = 1.0) -> List[float]:
    if not samples or src_sr <= 0 or dst_sr <= 0:
        return []
    step = (src_sr / float(dst_sr)) * pitch_ratio
    out_len = max(1, int(round(len(samples) / step)))
    out = [0.0] * out_len
    max_idx = len(samples) - 1
    for i in range(out_len):
        pos = i * step
        idx = int(pos)
        if idx >= max_idx:
            out[i] = samples[-1]
        else:
            frac = pos - idx
            out[i] = samples[idx] + (samples[idx + 1] - samples[idx]) * frac
    return out


def trim_and_normalize(samples: List[float], sr: int, max_sec: float = MAX_SEC) -> List[float]:
    if not samples:
        return []
    first = 0
    n = len(samples)
    while first < n and abs(samples[first]) < 0.005:
        first += 1
    if first >= n:
        return []
    last = n - 1
    while last > first and abs(samples[last]) < 0.005:
        last -= 1

    pre = int(sr * 0.010)
    post = int(sr * 0.024)
    start = max(0, first - pre)
    end = min(n, last + 1 + post)
    seg = samples[start:end]

    max_len = int(sr * max_sec)
    if len(seg) > max_len:
        # Si légèrement trop long, compresser légèrement dans le temps plutôt que couper brutalement
        if len(seg) <= int(max_len * 1.45):
            ratio = len(seg) / float(max_len)
            seg = resample_linear(seg, sr, sr, pitch_ratio=ratio)
        else:
            seg = seg[:max_len]

    if len(seg) < int(sr * 0.14):
        seg = seg + [0.0] * (int(sr * 0.16) - len(seg))

    fade_in = max(1, int(sr * 0.006))
    fade_out = max(1, int(sr * 0.022))
    seg_len = len(seg)
    peak = 0.0
    for i in range(seg_len):
        g = 1.0
        if i < fade_in:
            g *= i / float(fade_in)
        if seg_len - 1 - i < fade_out:
            g *= (seg_len - 1 - i) / float(fade_out)
        val = seg[i] * g
        seg[i] = val
        a = abs(val)
        if a > peak:
            peak = a

    if peak < 1e-4:
        return []
    gain = 0.91 / peak
    return [max(-0.99, min(0.99, v * gain)) for v in seg]


def write_wav_pcm16(path: Path, samples: List[float], sr: int = TARGET_SR) -> None:
    packed = struct.pack(
        f"<{len(samples)}h",
        *[max(-32767, min(32767, int(round(s * 32767.0)))) for s in samples],
    )
    with wave.open(str(path), "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.writeframes(packed)


def synthesize_with_piper(
    piper_bin: Path,
    model_path: Path,
    text: str,
    length_scale: float,
    tmp_wav: Path,
) -> bool:
    cmd = [
        str(piper_bin),
        "--model",
        str(model_path),
        "--length_scale",
        f"{length_scale:.2f}",
        "--output_file",
        str(tmp_wav),
    ]
    res = subprocess.run(
        cmd,
        input=(text + "\n").encode("utf-8"),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        timeout=25,
        check=False,
    )
    return res.returncode == 0 and tmp_wav.is_file() and tmp_wav.stat().st_size > 128


def synthesize_with_espeak(
    espeak_bin: Path,
    lang: str,
    text: str,
    speed_wpm: int,
    pitch: int,
    tmp_wav: Path,
) -> bool:
    voice = "fr-fr" if lang == "fr" else "en-us"
    cmd = [
        str(espeak_bin),
        "-v",
        voice,
        "-s",
        str(speed_wpm),
        "-p",
        str(pitch),
        "-w",
        str(tmp_wav),
        text,
    ]
    res = subprocess.run(
        cmd,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        timeout=20,
        check=False,
    )
    return res.returncode == 0 and tmp_wav.is_file() and tmp_wav.stat().st_size > 128


def synthesize_formant_stdlib(text: str, lang: str, rng: random.Random) -> List[float]:
    # Repli léger 100% stdlib Python (sans numpy) : chops syllabiques formantiques secs
    sr = TARGET_SR
    vowel_formants = [
        (730.0, 1260.0),  # a
        (400.0, 2120.0),  # e
        (290.0, 2260.0),  # i
        (440.0, 820.0),   # o
        (320.0, 860.0),   # u
    ]
    if lang == "fr":
        vowel_formants.append((290.0, 1850.0))  # y (u français)

    words = [w for w in text.split() if w]
    syllables = max(1, min(6, len(words) + sum(1 for c in text.lower() if c in "aeiouyéèêàù") // 3))
    syl_dur = rng.uniform(0.11, 0.17)
    total_sec = min(1.08, syllables * syl_dur + 0.08)
    n = int(total_sec * sr)
    base_f0 = rng.uniform(105.0, 255.0)
    out = [0.0] * n
    two_pi = 2.0 * math.pi

    f_seq = [rng.choice(vowel_formants) for _ in range(syllables)]
    phase = 0.0
    for i in range(n):
        t = i / float(sr)
        s_idx = min(syllables - 1, int(t / syl_dur))
        local_u = (t - s_idx * syl_dur) / syl_dur
        if local_u > 0.92 or t > syllables * syl_dur:
            continue
        env = math.sin(min(1.0, local_u / 0.18) * math.pi * 0.5) * math.exp(-max(0.0, local_u - 0.25) * 2.2)
        f0 = base_f0 * (1.06 - 0.14 * (t / total_sec) + 0.008 * math.sin(two_pi * 5.2 * t))
        phase += f0 / sr
        if phase >= 1.0:
            phase -= 1.0
        f1, f2 = f_seq[s_idx]
        exc = (
            math.sin(two_pi * phase) * 0.45
            + math.sin(two_pi * (f1 / sr) * i) * 0.35
            + math.sin(two_pi * (f2 / sr) * i) * 0.20
        )
        out[i] = exc * env * 0.72
    return out


def generate_language_bank(
    lang: str,
    target_count: int,
    out_root: Path,
    backend: str,
    seed: int,
) -> Tuple[int, str]:
    rng = random.Random(seed + (101 if lang == "fr" else 0))
    phrases = FRENCH_BANK if lang == "fr" else ENGLISH_BANK
    lang_dir = out_root / lang
    lang_dir.mkdir(parents=True, exist_ok=True)
    meta_path = lang_dir / "_metadata_vocals.jsonl"

    piper_bin = find_piper_binary()
    piper_models = find_piper_models(lang)
    espeak_bin = find_espeak_binary()

    chosen = backend
    if chosen == "auto":
        if piper_bin and piper_models:
            chosen = "piper"
        elif espeak_bin:
            chosen = "espeak"
        else:
            chosen = "formant"

    if chosen == "piper" and not (piper_bin and piper_models):
        print(f"[Vocal Bank] Piper indisponible pour '{lang}', repli auto.")
        chosen = "espeak" if espeak_bin else "formant"
    if chosen == "espeak" and not espeak_bin:
        print(f"[Vocal Bank] espeak-ng indisponible pour '{lang}', repli formant stdlib.")
        chosen = "formant"

    length_scales = [1.0, 0.88, 1.12]
    pitch_variants = [1.0, 0.87, 1.10]
    created = 0
    meta_lines: List[str] = []

    with tempfile.TemporaryDirectory(prefix="osf_vocal_bank_") as tmp_dir:
        tmp_wav = Path(tmp_dir) / "raw.wav"

        for idx in range(target_count):
            text = phrases[idx % len(phrases)]
            cycle = idx // len(phrases)
            ls = length_scales[cycle % len(length_scales)]
            pitch_ratio = 1.0 if cycle == 0 else pitch_variants[(idx + cycle) % len(pitch_variants)]
            model_name = "builtin_formant"
            samples: List[float] = []

            if chosen == "piper" and piper_bin and piper_models:
                model_file = piper_models[(idx + cycle) % len(piper_models)]
                model_name = model_file.stem
                ok = synthesize_with_piper(piper_bin, model_file, text, ls, tmp_wav)
                if ok:
                    raw, sr = read_wav_mono_float(tmp_wav)
                    samples = resample_linear(raw, sr, TARGET_SR, pitch_ratio=pitch_ratio)
                    tmp_wav.unlink(missing_ok=True)
            elif chosen == "espeak" and espeak_bin:
                model_name = espeak_bin.name
                wpm = [155, 180, 132][cycle % 3]
                pitch_val = [48, 38, 62][(idx + cycle) % 3]
                ok = synthesize_with_espeak(espeak_bin, lang, text, wpm, pitch_val, tmp_wav)
                if ok:
                    raw, sr = read_wav_mono_float(tmp_wav)
                    samples = resample_linear(raw, sr, TARGET_SR, pitch_ratio=1.0)
                    tmp_wav.unlink(missing_ok=True)
            else:
                samples = synthesize_formant_stdlib(text, lang, rng)

            clean = trim_and_normalize(samples, TARGET_SR, MAX_SEC)
            if not clean:
                continue

            fname = f"{chosen}_{lang}_{created:04d}.wav"
            dst = lang_dir / fname
            write_wav_pcm16(dst, clean, TARGET_SR)
            meta_lines.append(
                json.dumps(
                    {
                        "file": fname,
                        "lang": lang,
                        "text": text,
                        "backend": chosen,
                        "voice": model_name,
                        "length_scale": ls,
                        "pitch_ratio": round(pitch_ratio, 3),
                        "duration_ms": int(round(len(clean) * 1000.0 / TARGET_SR)),
                    },
                    ensure_ascii=False,
                )
            )
            created += 1

    meta_path.write_text("\n".join(meta_lines) + ("\n" if meta_lines else ""), encoding="utf-8")
    return created, chosen


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Génère une banque de samples vocaux secs FR/EN (44.1 kHz mono) pour ./train.sh"
    )
    parser.add_argument(
        "--per-lang",
        type=int,
        default=180,
        help="Nombre de samples secs à générer par langue (FR et EN). Défaut: 180.",
    )
    parser.add_argument(
        "--out-dir",
        type=str,
        default=str(Path(__file__).resolve().parent.parent / "data" / "raw_vocals"),
        help="Dossier racine de sortie (sous-dossiers en/ et fr/).",
    )
    parser.add_argument(
        "--backend",
        choices=("auto", "piper", "espeak", "formant"),
        default="auto",
        help="Moteur TTS local utilisé pour générer les WAV secs.",
    )
    parser.add_argument(
        "--langs",
        type=str,
        default="en,fr",
        help="Langues séparées par virgule (ex: en,fr ou fr).",
    )
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()

    out_root = Path(args.out_dir).resolve()
    langs = [x.strip().lower() for x in args.langs.split(",") if x.strip().lower() in ("en", "fr")]
    if not langs:
        print("[Erreur] Aucune langue valide dans --langs (utiliser en,fr).")
        return 1

    total = 0
    for lang in langs:
        count, used = generate_language_bank(lang, max(1, args.per_lang), out_root, args.backend, args.seed)
        total += count
        print(f"[Vocal Bank] {lang.upper()} : {count} samples secs générés ({used}) -> {out_root / lang}")

    print(f"[Vocal Bank] Terminé ({total} samples au total). Prêt pour ./train.sh !")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
