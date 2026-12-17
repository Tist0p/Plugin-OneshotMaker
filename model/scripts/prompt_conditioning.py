"""
Encodeur de conditionnement 100 % local partagé entre Python (entraînement)
et C++ (inférence VST3 via ONNX Runtime).
Produit un vecteur float32 de dimension 128 :
  [0]     : duration_norm (duration_ms / 1200.0)
  [1]     : sub_hz_norm   ((sub_hz - 30.0) / 60.0, ou 0.33 si libre)
  [2..10] : one-hot genre (9 genres)
  [11..34]: indicateurs de mots-clés acoustiques (24 descripteurs FR/EN)
  [35..127]: réservé (0.0) pour extensions futures (Snare, HiHat, Synth, Bass, Vocal)
"""

from __future__ import annotations

import unicodedata
import numpy as np

GENRES = [
    "Techno",
    "Trap / Hip-Hop",
    "House",
    "Hardstyle / Raw",
    "Drum & Bass",
    "Afro / Dancehall",
    "Boom Bap / Lo-Fi",
    "EDM / Big Room",
    "Rock / Acoustique",
]

KEYWORD_GROUPS: list[tuple[str, ...]] = [
    ("sec", "tight", "dry"),
    ("court", "short", "snappy"),
    ("precis", "clean", "propre"),
    ("long", "sustain", "tenue"),
    ("rond", "ronde", "round"),
    ("boomy", "boom"),
    ("808",),
    ("lourd", "heavy", "gras"),
    ("gated", "gate", "coupe"),
    ("sub", "infra"),
    ("profond", "deep", "grave"),
    ("punchy", "punch", "percutant"),
    ("club", "coffre", "frappe"),
    ("cliquant", "claquante", "claque", "click"),
    ("attaque", "tranchant", "beater", "pointu"),
    ("laser", "psy"),
    ("doux", "douce", "feutre", "muffled", "soft"),
    ("distordu", "distortion"),
    ("sature", "saturation", "overdrive", "crunch"),
    ("industriel", "indus", "raw"),
    ("hard", "agressif", "mordant"),
    ("lo-fi", "lofi", "12-bit"),
    ("vintage", "analogique", "analog", "tape"),
    ("chaud", "warm"),
]


def normalize_text(text: str) -> str:
    decomposed = unicodedata.normalize("NFD", text.lower())
    return "".join(ch for ch in decomposed if unicodedata.category(ch) != "Mn")


def encode_prompt_conditioning(
    prompt: str,
    genre: str,
    duration_ms: int,
    locked_sub_hz: float = 0.0,
) -> np.ndarray:
    vec = np.zeros(128, dtype=np.float32)

    dur = max(150.0, min(1200.0, float(duration_ms)))
    vec[0] = dur / 1200.0

    sub_hz = locked_sub_hz if locked_sub_hz > 20.0 else 50.0
    vec[1] = max(0.0, min(1.0, (sub_hz - 30.0) / 60.0))

    norm_genre = normalize_text(genre)
    for idx, g in enumerate(GENRES):
        if normalize_text(g) == norm_genre:
            vec[2 + idx] = 1.0
            break

    norm_prompt = normalize_text(prompt)
    for k_idx, synonyms in enumerate(KEYWORD_GROUPS):
        if any(word in norm_prompt for word in synonyms):
            vec[11 + k_idx] = 1.0

    return vec
