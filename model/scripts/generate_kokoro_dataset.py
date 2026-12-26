#!/usr/bin/env python3
"""Génère un grand dataset vocal studio 4 catégories via Kokoro-82M ONNX (enseignant).

Produit :
  - WAV 44.1 kHz mono normalisés (<= 1.20 s) pour EN Female, EN Male, FR Female, FR Male
  - manifest_kokoro_vocals.jsonl compatible train_kick_model.py (sound_type 4=EN, 23=FR)
  - metadata_piper_words.csv + wavs/ compatible tts_vits_trainer.py
"""

from __future__ import annotations

import argparse
import csv
import json
import random
import sys
from pathlib import Path

SCRIPT_DIR = Path(__file__).resolve().parent
if str(SCRIPT_DIR) not in sys.path:
    sys.path.insert(0, str(SCRIPT_DIR))

from kokoro_synthesize import resolve_available_voices, synthesize_kokoro_array  # noqa: E402


EN_PHRASES = [
    "the cake is a lie", "drop the bass", "let it go", "feel the beat",
    "midnight runner", "break the silence", "echo in the dark", "stay awake",
    "rise up", "turn it loud", "system online", "never look back",
    "electric soul", "shadow dance", "no fear", "right now",
    "listen closely", "open your eyes", "pure energy", "slow down",
    "hey", "yeah", "oh", "stop", "run", "wait", "listen", "breathe",
    "fire", "dream", "ghost", "power", "future", "forever", "danger",
    "welcome home", "fade away", "heartbeat", "neon lights", "lost in sound",
    "push it harder", "feel alive", "keep moving", "wake up",
]

FR_PHRASES = [
    "le gâteau est un mensonge", "lâche le son", "écoute bien", "nuit noire",
    "monde libre", "reste ici", "viens maintenant", "sans peur",
    "cœur battant", "ombre claire", "feu ardent", "rêve éveillé",
    "plus fort", "toujours là", "jamais seul", "sous la pluie",
    "bonjour", "salut", "oui", "non", "stop", "viens", "écoute", "respire",
    "écho", "lumière", "voix basse", "temps mort", "machine libre", "futur sombre",
    "laisse aller", "monte le son", "tout s'arrête", "encore une fois",
    "dans le noir", "pure énergie", "calme toi", "trop tard",
]

STYLES = ["default", "warm", "deep", "bright", "whisper", "british", "cinematic", "energetic"]
GENRES = ["Trap / Hip-Hop", "Pop", "Techno", "House", "Drum & Bass", "EDM", "Lo-Fi"]

STYLE_DESCRIPTORS = {
    "default":   ("voix naturelle studio claire", 0.0),
    "warm":      ("voix chaude douce intime feutrée", -10.0),
    "deep":      ("voix grave profonde baryton sombre", -35.0),
    "bright":    ("voix claire brillante aiguë pop", 25.0),
    "whisper":   ("voix whisper chuchotée soufflée intime", 10.0),
    "british":   ("voix british cinématographique élégante", 0.0),
    "cinematic": ("voix épique cinématographique dramatique", -15.0),
    "energetic": ("voix énergique punchy rapide dynamique", 20.0),
}


def fit_to_oneshot(samples, sr: int, max_sec: float, np):
    max_n = int(sr * max_sec)
    if samples.size > max_n:
        y = samples[:max_n].copy()
        fade = min(int(sr * 0.035), y.size // 4)
        if fade > 0:
            y[-fade:] *= np.linspace(1.0, 0.0, num=fade, dtype=np.float32)
        return y
    return samples


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Génère un dataset vocal multi-catégories studio avec Kokoro-82M (enseignant)."
    )
    parser.add_argument("--model", type=Path, required=True)
    parser.add_argument("--voices", type=Path, required=True)
    parser.add_argument("--out-dir", type=Path, default=Path("model/data/kokoro_studio"))
    parser.add_argument("--manifest", type=Path, default=Path("model/data/manifest_kokoro_vocals.jsonl"))
    parser.add_argument("--clips-per-cat", type=int, default=400, help="Clips générés pour chacune des 4 catégories.")
    parser.add_argument("--sample-rate", type=int, default=44100)
    parser.add_argument("--max-sec", type=float, default=1.20)
    parser.add_argument("--seed", type=int, default=42)
    args = parser.parse_args()

    if not args.model.is_file() or not args.voices.is_file():
        raise SystemExit(f"[kokoro-dataset] Modèle ou voices introuvable : {args.model} / {args.voices}")

    import numpy as np  # type: ignore
    import soundfile as sf  # type: ignore
    from kokoro_onnx import Kokoro  # type: ignore

    rng = random.Random(args.seed)
    kokoro = Kokoro(str(args.model), str(args.voices))
    available = resolve_available_voices(kokoro)

    categories = [
        ("en_female", "en-us", "female", 4,  EN_PHRASES, 225.0),
        ("en_male",   "en-us", "male",   4,  EN_PHRASES, 115.0),
        ("fr_female", "fr-fr", "female", 23, FR_PHRASES, 220.0),
        ("fr_male",   "fr-fr", "male",   23, FR_PHRASES, 112.0),
    ]

    args.out_dir.mkdir(parents=True, exist_ok=True)
    wavs_flat_dir = args.out_dir / "wavs"
    wavs_flat_dir.mkdir(parents=True, exist_ok=True)
    args.manifest.parent.mkdir(parents=True, exist_ok=True)
    csv_path = args.out_dir / "metadata_piper_words.csv"

    total_written = 0
    with args.manifest.open("w", encoding="utf-8") as mf, csv_path.open("w", encoding="utf-8", newline="") as cf:
        writer = csv.writer(cf, delimiter="|")
        for cat_name, base_lang, gender, sound_type_id, phrases, base_f0 in categories:
            cat_dir = args.out_dir / cat_name
            cat_dir.mkdir(parents=True, exist_ok=True)
            print(f"[kokoro-dataset] Génération {cat_name} ({args.clips_per_cat} clips)...", flush=True)

            for i in range(args.clips_per_cat):
                phrase = phrases[i % len(phrases)]
                style = STYLES[(i // 2 + rng.randint(0, 2)) % len(STYLES)]
                if base_lang == "fr-fr" and style == "british":
                    style = "cinematic"
                speed = rng.uniform(0.92, 1.24)
                seed_i = rng.randint(0, 10000)

                try:
                    wav, eff_lang, blend_label = synthesize_kokoro_array(
                        kokoro=kokoro,
                        available=available,
                        text=phrase,
                        lang=base_lang,
                        gender=gender,
                        style=style,
                        seed=seed_i,
                        speed=speed,
                        target_sr=args.sample_rate,
                        np=np,
                    )
                except Exception as exc:
                    print(f"  [warn] skip {cat_name} #{i}: {exc}", flush=True)
                    continue

                wav = fit_to_oneshot(wav, args.sample_rate, args.max_sec, np)
                if wav.size < int(args.sample_rate * 0.14):
                    continue

                clip_id = f"{cat_name}_{i:04d}_{style}"
                wav_path = wavs_flat_dir / f"{clip_id}.wav"
                sf.write(str(wav_path), wav, args.sample_rate, subtype="PCM_16")

                desc, hz_delta = STYLE_DESCRIPTORS.get(style, STYLE_DESCRIPTORS["default"])
                gender_word = "femme féminine" if gender == "female" else "homme masculine"
                lang_word = "français" if base_lang == "fr-fr" else "english"
                prompt = f"voix {lang_word} {gender_word} {desc}"
                dur_ms = int(round(wav.size * 1000.0 / float(args.sample_rate)))

                rec = {
                    "id": clip_id,
                    "file": str(wav_path),
                    "prompt": prompt,
                    "text": phrase,
                    "genre": rng.choice(GENRES),
                    "duration_ms": dur_ms,
                    "sub_hz": round(max(65.0, min(320.0, base_f0 + hz_delta + rng.uniform(-12.0, 12.0))), 2),
                    "sound_type": sound_type_id,
                    "category": cat_name,
                    "lang": eff_lang,
                    "gender": gender,
                    "style": style,
                    "voice_blend": blend_label,
                }
                mf.write(json.dumps(rec, ensure_ascii=False) + "\n")
                writer.writerow([clip_id, phrase, phrase])
                total_written += 1

                if (i + 1) % 50 == 0 or (i + 1) == args.clips_per_cat:
                    print(f"  [{cat_name}] {i + 1}/{args.clips_per_cat}", flush=True)

    print(f"[kokoro-dataset] Terminé : {total_written} clips -> {args.manifest}")
    print(f"  CSV TTS/VITS : {csv_path}")


if __name__ == "__main__":
    main()
