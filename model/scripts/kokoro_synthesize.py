#!/usr/bin/env python3
"""Synthèse vocale studio 100 % locale et hors-ligne via Kokoro-82M (kokoro-onnx).

Couvre les 4 catégories vocales :
  - EN Female : mélanges vectoriels (style blending) sur 8 voix studio US/UK
  - EN Male   : mélanges vectoriels (style blending) sur les voix masculines US/UK
  - FR Female : ff_siwis natif (découverte auto de nouvelles voix ff_* si présentes)
  - FR Male   : voix native fm_* si présente, sinon conversion vocale masculine
                propre à partir de ff_siwis (prononciation française authentique
                + abaissement pitch/formants/chaleur thoracique)
"""

from __future__ import annotations

import argparse
import math
import sys
from pathlib import Path
from typing import Any


EN_FEMALE_BLENDS: dict[str, list[tuple[str, float]]] = {
    "whisper":   [("af_nicole", 0.72), ("af_bella", 0.28)],
    "warm":      [("af_sarah", 0.58), ("af_heart", 0.42)],
    "deep":      [("af_sarah", 0.55), ("af_nicole", 0.45)],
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

EN_MALE_BLENDS: dict[str, list[tuple[str, float]]] = {
    "whisper":   [("am_onyx", 0.58), ("bm_george", 0.42)],
    "warm":      [("am_michael", 0.60), ("bm_george", 0.40)],
    "deep":      [("am_onyx", 0.62), ("am_fenrir", 0.38)],
    "bright":    [("am_puck", 0.56), ("am_liam", 0.44)],
    "energetic": [("am_fenrir", 0.55), ("am_puck", 0.45)],
    "british":   [("bm_george", 0.64), ("bm_daniel", 0.36)],
    "cinematic": [("bm_george", 0.54), ("am_onyx", 0.46)],
    "default":   [("am_michael", 0.62), ("am_adam", 0.38)],
}

EN_MALE_ROTATION: list[list[tuple[str, float]]] = [
    [("am_michael", 0.65), ("am_adam", 0.35)],
    [("am_adam", 0.60), ("bm_george", 0.40)],
    [("bm_george", 0.64), ("am_michael", 0.36)],
    [("bm_lewis", 0.58), ("am_adam", 0.42)],
    [("am_onyx", 0.56), ("am_liam", 0.44)],
    [("am_fenrir", 0.54), ("bm_daniel", 0.46)],
]


def resolve_available_voices(kokoro: Any) -> set[str]:
    if hasattr(kokoro, "get_voices"):
        try:
            return set(kokoro.get_voices())
        except Exception:
            pass
    if hasattr(kokoro, "voices") and isinstance(kokoro.voices, dict):
        return set(kokoro.voices.keys())
    return set()


def pick_blend_recipe(
    lang: str,
    gender: str,
    style: str,
    seed: int,
    available: set[str] | None = None,
) -> tuple[list[tuple[str, float]], str, bool]:
    """Retourne (recipe, effective_lang, needs_fr_male_conversion)."""
    is_fr = lang.lower().startswith("fr")
    is_male = gender.lower() == "male"
    st = style.lower().strip()
    avail = available or set()

    if is_fr:
        if is_male:
            native_fm = sorted(v for v in avail if v.startswith("fm_"))
            if native_fm:
                v0 = native_fm[abs(int(seed)) % len(native_fm)]
                return [(v0, 1.0)], "fr-fr", False
            # Pas de voix fm_* native dans kokoro v1.0 : synthèse FR authentique via ff_siwis + conversion masculine studio
            return [("ff_siwis", 1.0)], "fr-fr", True
        native_ff = sorted(v for v in avail if v.startswith("ff_"))
        if len(native_ff) > 1:
            v0 = native_ff[abs(int(seed)) % len(native_ff)]
            v1 = native_ff[(abs(int(seed)) + 1) % len(native_ff)]
            return [(v0, 0.70), (v1, 0.30)], "fr-fr", False
        return [("ff_siwis", 1.0)], "fr-fr", False

    if is_male:
        if st in EN_MALE_BLENDS and st != "default":
            recipe = EN_MALE_BLENDS[st]
        else:
            recipe = EN_MALE_ROTATION[abs(int(seed)) % len(EN_MALE_ROTATION)]
        use_lang = "en-gb" if (st in {"british", "cinematic"} or lang.lower() == "en-gb" or recipe[0][0].startswith("bm_")) else "en-us"
        return recipe, use_lang, False

    # EN Female
    if st in EN_FEMALE_BLENDS and st != "default":
        recipe = EN_FEMALE_BLENDS[st]
    else:
        recipe = EN_FEMALE_ROTATION[abs(int(seed)) % len(EN_FEMALE_ROTATION)]
    use_lang = "en-gb" if (st in {"british", "cinematic"} or lang.lower() == "en-gb" or recipe[0][0].startswith("bf_")) else "en-us"
    return recipe, use_lang, False


def build_voice_embedding(
    kokoro: Any,
    recipe: list[tuple[str, float]],
    available: set[str],
    np: Any,
) -> tuple[Any, str]:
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

    fallback_candidates = ["af_heart", "af_bella", "af_sarah", "ff_siwis", "am_michael", "am_adam"]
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


def convert_french_female_to_male(samples: Any, sr: int, style: str, seed: int, np: Any) -> Any:
    """Conversion masculine naturelle pour FR (prononciation ff_siwis conservée + pitch/tract/chaleur)."""
    y = np.asarray(samples, dtype=np.float32).reshape(-1)
    if y.size < 64:
        return y

    # Semitones down slightly varied per seed/style for distinct male personas
    base_semitones = -5.2
    if style == "deep":
        base_semitones = -6.6
    elif style == "bright":
        base_semitones = -4.3
    elif style == "cinematic":
        base_semitones = -5.8
    jitter_st = ((abs(int(seed)) % 5) - 2) * 0.25
    pitch_ratio = 2.0 ** ((base_semitones + jitter_st) / 12.0)  # ~0.70 - 0.78

    # Smooth resample lowers both f0 and formants coherently (natural male chest tract)
    n_out = max(64, int(round(y.size / pitch_ratio)))
    x_old = np.linspace(0.0, 1.0, num=y.size, endpoint=False)
    x_new = np.linspace(0.0, 1.0, num=n_out, endpoint=False)
    y_m = np.interp(x_new, x_old, y).astype(np.float32)

    # Subtle male chest warmth (~150 Hz boost) + gentle smoothing of high sibilance
    spec = np.fft.rfft(y_m)
    freqs = np.fft.rfftfreq(y_m.size, d=1.0 / float(sr))
    chest = 1.0 + 0.34 * np.exp(-((freqs - 155.0) / 95.0) ** 2)
    presence = 1.0 + 0.14 * np.exp(-((freqs - 2600.0) / 1100.0) ** 2)
    tilt = np.where(freqs > 6500.0, 0.88, 1.0)
    y_m = np.fft.irfft(spec * chest * presence * tilt, n=y_m.size).astype(np.float32)
    return y_m


def apply_style_micro_shaping(samples: Any, sr: int, is_fr: bool, style: str, np: Any) -> Any:
    """Raffinement spectral léger selon le style (utile surtout pour ff_siwis FR monovoix)."""
    if not is_fr or style in {"default", ""}:
        return samples
    y = np.asarray(samples, dtype=np.float32).reshape(-1)
    if y.size < 64:
        return y
    spec = np.fft.rfft(y)
    freqs = np.fft.rfftfreq(y.size, d=1.0 / float(sr))
    eq = np.ones_like(freqs, dtype=np.float32)
    if style == "warm" or style == "deep":
        eq *= (1.0 + 0.22 * np.exp(-((freqs - 240.0) / 160.0) ** 2)).astype(np.float32)
        eq *= np.where(freqs > 5500.0, 0.86, 1.0).astype(np.float32)
    elif style in {"bright", "energetic"}:
        eq *= (1.0 + 0.20 * np.exp(-((freqs - 3800.0) / 1600.0) ** 2)).astype(np.float32)
    elif style == "whisper":
        eq *= (1.0 + 0.18 * np.exp(-((freqs - 2800.0) / 1500.0) ** 2)).astype(np.float32)
        eq *= np.where(freqs < 160.0, 0.72, 1.0).astype(np.float32)
    return np.fft.irfft(spec * eq, n=y.size).astype(np.float32)


def polish_waveform(samples: Any, sr: int, np: Any) -> Any:
    y = np.asarray(samples, dtype=np.float32).reshape(-1)
    if y.size == 0:
        return y
    y = y - float(np.mean(y))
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


def synthesize_kokoro_array(
    kokoro: Any,
    available: set[str],
    text: str,
    lang: str,
    gender: str,
    style: str,
    seed: int,
    speed: float,
    target_sr: int,
    np: Any,
) -> tuple[Any, str, str]:
    recipe, effective_lang, convert_fr_male = pick_blend_recipe(lang, gender, style, seed, available)
    voice_emb, blend_label = build_voice_embedding(kokoro, recipe, available, np)
    eff_speed = max(0.65, min(1.45, float(speed)))
    if style.lower() == "whisper":
        eff_speed = max(0.72, eff_speed * 0.94)
    if convert_fr_male:
        eff_speed = min(1.38, eff_speed * 1.12)  # Compense l'étirement dû au pitch-drop -5 st
        blend_label += "->fr_male"

    samples, sr = kokoro.create(text=text, voice=voice_emb, speed=eff_speed, lang=effective_lang)
    out = np.asarray(samples, dtype=np.float32)
    if convert_fr_male:
        out = convert_french_female_to_male(out, int(sr), style.lower(), seed, np)
    else:
        out = apply_style_micro_shaping(out, int(sr), effective_lang.startswith("fr"), style.lower(), np)
    out = resample_audio(out, int(sr), int(target_sr), np)
    out = polish_waveform(out, int(target_sr), np)
    return out, effective_lang, blend_label


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Synthèse vocale locale haute qualité via Kokoro-82M ONNX (EN/FR, Femme/Homme, Style Blending)."
    )
    parser.add_argument("--model", type=Path, required=True, help="Chemin vers kokoro-v1.0.onnx ou kokoro-v1.0.int8.onnx")
    parser.add_argument("--voices", type=Path, required=True, help="Chemin vers voices-v1.0.bin")
    parser.add_argument("--text", type=str, default="", help="Phrase à prononcer.")
    parser.add_argument("--text-file", type=Path, default=None, help="Fichier UTF-8 contenant la phrase à prononcer.")
    parser.add_argument("--output", type=Path, default=None, help="Fichier WAV de sortie.")
    parser.add_argument("--lang", type=str, default="en-us", help="Langue (en-us, en-gb, fr-fr).")
    parser.add_argument("--gender", choices=["female", "male"], default="female")
    parser.add_argument("--style", type=str, default="default", help="Style: default, warm, deep, bright, whisper, british, cinematic, energetic")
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

    out, effective_lang, blend_label = synthesize_kokoro_array(
        kokoro=kokoro,
        available=available,
        text=text,
        lang=args.lang,
        gender=args.gender,
        style=args.style,
        seed=args.seed,
        speed=args.speed,
        target_sr=args.sample_rate,
        np=np,
    )

    args.output.parent.mkdir(parents=True, exist_ok=True)
    sf.write(str(args.output), out, int(args.sample_rate), subtype="PCM_16")
    print(f"[kokoro] OK ({effective_lang}, {args.gender}, {blend_label}, {len(out)} samples @ {args.sample_rate} Hz)", file=sys.stderr)


if __name__ == "__main__":
    main()
