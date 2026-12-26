#!/usr/bin/env python3
"""Synthèse vocale studio 100 % locale et hors-ligne via Kokoro-82M (kokoro-onnx).

Supporte le mélange vectoriel de styles (style blending) pour créer des timbres
féminins anglais ultra-naturels, intimes ou expressifs sans API cloud.
"""

from __future__ import annotations

import argparse
import math
import sys
from pathlib import Path
from typing import Any


# Recettes de mélange de styles (somme des poids = 1.0)
EN_FEMALE_BLENDS: dict[str, list[tuple[str, float]]] = {
    "whisper":   [("af_nicole", 0.72), ("af_bella", 0.28)],
    "warm":      [("af_sarah", 0.58), ("af_heart", 0.42)],
    "bright":    [("af_sky", 0.56), ("af_nova", 0.44)],
    "energetic": [("af_sky", 0.52), ("af_aoede", 0.48)],
    "british":   [("bf_emma", 0.68), ("af_heart", 0.32)],
    "cinematic": [("bf_emma", 0.55), ("af_sarah", 0.45)],
    "default":   [("af_heart", 0.55), ("af_bella", 0.45)],
}

EN_FEMALE_ROTATION: list[list[tuple[str, float]]] = [
    [("af_heart", 0.60), ("af_bella", 0.40)],
    [("af_sarah", 0.55), ("af_sky", 0.45)],
    [("af_bella", 0.58), ("af_aoede", 0.42)],
    [("bf_emma", 0.62), ("af_nova", 0.38)],
    [("af_nova", 0.54), ("af_heart", 0.46)],
    [("af_aoede", 0.52), ("af_sarah", 0.48)],
]

EN_MALE_ROTATION: list[list[tuple[str, float]]] = [
    [("am_michael", 0.65), ("am_adam", 0.35)],
    [("am_adam", 0.60), ("bm_george", 0.40)],
    [("bm_george", 0.64), ("am_michael", 0.36)],
    [("bm_lewis", 0.58), ("am_adam", 0.42)],
]

FR_FEMALE_RECIPES: dict[str, list[tuple[str, float]]] = {
    "default": [("ff_siwis", 1.0)],
}


def resolve_available_voices(kokoro: Any) -> set[str]:
    if hasattr(kokoro, "get_voices"):
        try:
            return set(kokoro.get_voices())
        except Exception:
            pass
    if hasattr(kokoro, "voices") and isinstance(kokoro.voices, dict):
        return set(kokoro.voices.keys())
    return set()


def pick_blend_recipe(lang: str, gender: str, style: str, seed: int) -> tuple[list[tuple[str, float]], str]:
    is_fr = lang.startswith("fr")
    is_male = gender.lower() == "male"
    st = style.lower().strip()

    if is_fr:
        return FR_FEMALE_RECIPES["default"], "fr-fr"

    if is_male:
        if st in {"british", "cinematic"}:
            return [("bm_george", 0.68), ("bm_lewis", 0.32)], "en-gb"
        idx = abs(int(seed)) % len(EN_MALE_ROTATION)
        recipe = EN_MALE_ROTATION[idx]
        use_lang = "en-gb" if recipe[0][0].startswith("b") else "en-us"
        return recipe, use_lang

    # EN Female (V3 flagship studio quality)
    if st in EN_FEMALE_BLENDS and st != "default":
        recipe = EN_FEMALE_BLENDS[st]
    else:
        idx = abs(int(seed)) % len(EN_FEMALE_ROTATION)
        recipe = EN_FEMALE_ROTATION[idx]

    use_lang = "en-gb" if (st in {"british", "cinematic"} or lang == "en-gb" or recipe[0][0].startswith("bf_")) else "en-us"
    return recipe, use_lang


def build_voice_embedding(kokoro: Any, recipe: list[tuple[str, float]], available: set[str], np: Any) -> Any:
    weighted_sum = None
    total_w = 0.0
    used_names: list[str] = []

    for voice_name, weight in recipe:
        if available and voice_name not in available:
            continue
        try:
            vec = kokoro.get_voice_style(voice_name)
            arr = np.asarray(vec, dtype=np.float32)
            if weighted_sum is None:
                weighted_sum = arr * float(weight)
            else:
                weighted_sum = weighted_sum + arr * float(weight)
            total_w += float(weight)
            used_names.append(f"{voice_name}:{weight:.2f}")
        except Exception:
            continue

    if weighted_sum is not None and total_w > 0.0:
        return weighted_sum / total_w, "+".join(used_names)

    # Fallback: first valid voice from bundle
    fallback_candidates = ["af_heart", "af_bella", "af_sarah", "ff_siwis", "am_michael"]
    if available:
        for cand in fallback_candidates:
            if cand in available:
                return cand, cand
        first = sorted(available)[0]
        return first, first
    return "af_heart", "af_heart"


def resample_audio(samples: Any, src_sr: int, dst_sr: int, np: Any) -> Any:
    if src_sr == dst_sr or samples.size == 0:
        return samples.astype(np.float32, copy=False)
    try:
        from scipy.signal import resample_poly

        g = math.gcd(int(src_sr), int(dst_sr))
        return resample_poly(samples, int(dst_sr) // g, int(src_sr) // g).astype(np.float32, copy=False)
    except Exception:
        n_out = max(1, int(round(samples.size * float(dst_sr) / float(src_sr))))
        x_old = np.linspace(0.0, 1.0, num=samples.size, endpoint=False)
        x_new = np.linspace(0.0, 1.0, num=n_out, endpoint=False)
        return np.interp(x_new, x_old, samples).astype(np.float32)


def polish_waveform(samples: Any, sr: int, np: Any) -> Any:
    y = np.asarray(samples, dtype=np.float32).reshape(-1)
    if y.size == 0:
        return y
    # DC offset removal
    y = y - float(np.mean(y))
    # Trim excess outer silence while keeping subtle natural breath room
    thr = 0.0035
    idx = np.flatnonzero(np.abs(y) > thr)
    if idx.size > 0:
        pre = int(sr * 0.012)
        post = int(sr * 0.032)
        i0 = max(0, int(idx[0]) - pre)
        i1 = min(y.size, int(idx[-1]) + 1 + post)
        y = y[i0:i1]
    peak = float(np.max(np.abs(y))) if y.size else 0.0
    if peak > 1e-5:
        y = y * (0.90 / peak)
    return y.astype(np.float32, copy=False)


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Synthèse vocale locale haute qualité via Kokoro-82M ONNX avec mélange de styles."
    )
    parser.add_argument("--model", type=Path, required=True, help="Chemin vers kokoro-v1.0.onnx ou kokoro-v1.0.int8.onnx")
    parser.add_argument("--voices", type=Path, required=True, help="Chemin vers voices-v1.0.bin")
    parser.add_argument("--text", type=str, default="", help="Phrase à prononcer.")
    parser.add_argument("--text-file", type=Path, default=None, help="Fichier UTF-8 contenant la phrase à prononcer.")
    parser.add_argument("--output", type=Path, default=None, help="Fichier WAV de sortie.")
    parser.add_argument("--lang", type=str, default="en-us", help="Langue (en-us, en-gb, fr-fr).")
    parser.add_argument("--gender", choices=["female", "male"], default="female")
    parser.add_argument("--style", type=str, default="default", help="Style: default, warm, bright, whisper, british, cinematic, energetic")
    parser.add_argument("--seed", type=int, default=0, help="Graine de variation du mélange vocal.")
    parser.add_argument("--speed", type=float, default=1.0, help="Vitesse de parole (0.65 - 1.45).")
    parser.add_argument("--sample-rate", type=int, default=44100, help="Fréquence d'échantillonnage WAV de sortie.")
    parser.add_argument("--list-voices", action="store_true", help="Liste les voix disponibles dans voices-v1.0.bin.")
    args = parser.parse_args()

    if not args.model.is_file() or not args.voices.is_file():
        raise SystemExit(f"[kokoro] Modèle ou voices introuvable : {args.model} / {args.voices}")

    import numpy as np  # type: ignore
    import soundfile as sf  # type: ignore
    from kokoro_onnx import Kokoro  # type: ignore

    kokoro = Kokoro(str(args.model), str(args.voices))
    available = resolve_available_voices(kokoro)

    if args.list_voices:
        for v in sorted(available):
            print(v)
        return

    text = args.text.strip()
    if args.text_file is not None and args.text_file.is_file():
        text = args.text_file.read_text(encoding="utf-8", errors="ignore").strip()
    if not text:
        raise SystemExit("[kokoro] Texte vide (--text ou --text-file requis).")
    if args.output is None:
        raise SystemExit("[kokoro] Fichier de sortie requis (--output).")

    recipe, effective_lang = pick_blend_recipe(args.lang, args.gender, args.style, args.seed)
    voice_emb, blend_label = build_voice_embedding(kokoro, recipe, available, np)
    speed = max(0.65, min(1.45, float(args.speed)))

    # Whisper style uses a slightly softer, more intimate delivery speed
    if args.style.lower() == "whisper":
        speed = max(0.72, speed * 0.94)

    samples, sr = kokoro.create(text=text, voice=voice_emb, speed=speed, lang=effective_lang)
    out = resample_audio(np.asarray(samples, dtype=np.float32), int(sr), int(args.sample_rate), np)
    out = polish_waveform(out, int(args.sample_rate), np)

    args.output.parent.mkdir(parents=True, exist_ok=True)
    sf.write(str(args.output), out, int(args.sample_rate), subtype="PCM_16")
    print(f"[kokoro] OK ({effective_lang}, {blend_label}, {len(out)} samples @ {args.sample_rate} Hz)", file=sys.stderr)


if __name__ == "__main__":
    main()
