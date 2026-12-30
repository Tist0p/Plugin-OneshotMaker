"""
Encodeur de conditionnement 100 % local partagé entre Python (entraînement)
et C++ (inférence VST3 via ONNX Runtime).
Produit un vecteur float32 de dimension 128 :
  [0]      : duration_norm (duration_ms / 1200.0)
  [1]      : sub_hz_norm   ((sub_hz - 30.0) / 60.0, ou 0.333 si libre)
  [2..10]  : one-hot genre (9 genres)
  [11..34] : 24 indicateurs de mots-clés acoustiques historiques (FR/EN)
  [35..40] : encodage V.1/V.2 soundType (0 = Kick V.0 tout à zéro ;
             35 = Snare [1], 36 = Hi-Hat [2], 37 = OpenHat [6], 38 = Tom [7],
             39 = Bass [5], 40 = code scalaire V.2 mélodique :
             Bell [8]=0.20, Flute [9]=0.33, Harpe [10]=0.46, Violon [11]=0.59,
             Piano [12]=0.72, Guitare [13]=0.86, Accordéon [14]=1.00)
  [41..63] : 23 indicateurs de mots-clés acoustiques enrichis (matériel, texture, dynamique)
  [64..127]: embedding texte sémantique 64-D normalisé L2 (encodeur ONNX ou repli déterministe)
"""

from __future__ import annotations

import math
import unicodedata
import numpy as np

MAX_TEXT_TOKENS = 48
TEXT_VOCAB_SIZE = 8192
TEXT_EMBED_DIM = 64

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

# Dimensions [11..34] — 24 groupes historiques préservés pour rétrocompatibilité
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

# Dimensions [41..63] — 23 groupes FR/EN enrichis (T3.2)
EXTENDED_KEYWORD_GROUPS: list[tuple[str, ...]] = [
    ("909", "tr909", "tr-909"),
    ("707", "606", "linn", "drum machine", "boite a rythme"),
    ("rumble", "warehouse", "berlin", "berliner", "reverb tail"),
    ("gabber", "uptempo", "piep", "terror", "hardcore"),
    ("acoustique", "acoustic", "live", "batterie", "real", "naturel"),
    ("creux", "hollow", "tubular", "tube"),
    ("bois", "woody", "wood", "boise"),
    ("metallique", "metallic", "metal", "clank"),
    ("vinyl", "vinyle", "dusty", "poussiere", "crackle"),
    ("compresse", "compressed", "squash", "limite", "brickwall", "slam"),
    ("snap", "claquant", "transient", "transitoire", "percussif"),
    ("acid", "acide", "303", "reso", "resonant"),
    ("glide", "pitch bend", "glissando", "slide"),
    ("octave", "sub-octave", "harmonie", "harmonique"),
    ("filtre", "filtered", "lowpass", "etouffe", "sombre", "dark"),
    ("brillant", "bright", "airy", "aere", "ouvert", "open"),
    ("psytrance", "rolling", "gallop", "trippy"),
    ("ukg", "garage", "2-step", "2step"),
    ("jungle", "breakbeat", "amen", "break"),
    ("minimal", "micro", "hypnotic", "hypnotique"),
    ("layered", "layer", "empile", "stack", "epais", "thick"),
    ("modern", "moderne", "edm", "festival", "stadium"),
    ("club ready", "studio", "mastered", "mix ready", "pro"),
]


def normalize_text(text: str) -> str:
    decomposed = unicodedata.normalize("NFD", text.lower())
    return "".join(ch for ch in decomposed if unicodedata.category(ch) != "Mn")


def fnv1a_32(text: str) -> int:
    h = 2166136261
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 16777619) & 0xFFFFFFFF
    return h


def extract_alnum_words(text: str) -> list[str]:
    norm = normalize_text(text)
    words: list[str] = []
    cur: list[str] = []
    for ch in norm:
        if ("a" <= ch <= "z") or ("0" <= ch <= "9"):
            cur.append(ch)
        elif cur:
            words.append("".join(cur))
            cur.clear()
    if cur:
        words.append("".join(cur))
    return words


def tokenize_prompt_for_text_encoder(
    prompt: str,
    genre: str = "",
    max_len: int = MAX_TEXT_TOKENS,
) -> tuple[np.ndarray, np.ndarray]:
    """
    Tokeniseur déterministe identique en Python et en C++17 (aucune dépendance externe).
    Retourne token_ids int64[max_len] et attention_mask float32[max_len].
    """
    combined = f"{genre} {prompt}".strip()
    words = extract_alnum_words(combined)

    tokens = [1]  # CLS
    span = TEXT_VOCAB_SIZE - 2  # 8190
    for w in words:
        if len(tokens) >= max_len:
            break
        tokens.append(2 + (fnv1a_32(f"w:{w}") % span))
        if len(w) >= 3:
            max_grams = min(len(w) - 2, 4)
            for i in range(max_grams):
                if len(tokens) >= max_len:
                    break
                tokens.append(2 + (fnv1a_32(f"g:{w[i : i + 3]}") % span))

    ids = np.zeros(max_len, dtype=np.int64)
    mask = np.zeros(max_len, dtype=np.float32)
    count = min(len(tokens), max_len)
    for i in range(count):
        ids[i] = tokens[i]
        mask[i] = 1.0
    return ids, mask


def compute_fallback_text_embedding(token_ids: np.ndarray) -> np.ndarray:
    """
    Projection déterministe bit-exacte (identique en C++ et Python) utilisée lorsque
    aucun encodeur texte ONNX externe n'est chargé.
    """
    emb = np.zeros(TEXT_EMBED_DIM, dtype=np.float32)
    has_content = False
    for raw_tid in token_ids:
        tid = int(raw_tid)
        if tid <= 1:
            continue
        has_content = True
        for d in range(TEXT_EMBED_DIM):
            s = (tid * 747796405 + d * 2891336453 + 1) & 0xFFFFFFFF
            s ^= (s >> 16)
            s = (s * 2246822519) & 0xFFFFFFFF
            s ^= (s >> 13)
            proj = ((s & 0xFFFF) / 32767.5) - 1.0
            emb[d] += np.float32(proj)

    if not has_content:
        emb[0] = 1.0
        return emb

    norm = float(math.sqrt(float(np.sum(emb * emb))))
    if norm > 1e-6:
        emb /= np.float32(norm)
    return emb


def parse_sound_type_id(raw_sound_type: int | str | None) -> int:
    if raw_sound_type is None:
        return 0
    if isinstance(raw_sound_type, (int, float)):
        return int(raw_sound_type)
    val = normalize_text(str(raw_sound_type)).strip()
    if val.isdigit():
        return int(val)
    name_map = {
        "kick": 0,
        "snare": 1,
        "hihat": 2,
        "hi-hat": 2,
        "hat": 2,
        "synth": 3,
        "synth_lead": 3,
        "lead": 3,
        "vocal": 4,
        "vocal_en": 4,
        "voice_en": 4,
        "bass": 5,
        "openhat": 6,
        "open-hat": 6,
        "open hat": 6,
        "tom": 7,
        "bell": 8,
        "cloche": 8,
        "flute": 9,
        "flute traversiere": 9,
        "harp": 10,
        "harpe": 10,
        "violin": 11,
        "violon": 11,
        "piano": 12,
        "guitar": 13,
        "guitare": 13,
        "accordion": 14,
        "accordeon": 14,
        "riser": 15,
        "trumpet": 16,
        "trompette": 16,
        "noise_texture": 17,
        "texture": 17,
        "synth_pad": 18,
        "pad": 18,
        "synth_stab": 19,
        "stab": 19,
        "synth_acid": 20,
        "acid": 20,
        "synth_brass": 21,
        "brass": 21,
        "pluck": 22,
        "keys_pluck": 22,
        "vocal_fr": 23,
        "voice_fr": 23,
        "clap": 24,
        "shaker": 25,
        "crash": 26,
        "ride": 27,
        "cowbell": 28,
        "sub_808": 29,
        "808sub": 29,
        "808 sub": 29,
        "spinz_808": 30,
        "808spin": 30,
        "808 spinz": 30,
        "reese_bass": 31,
        "reesebass": 31,
        "reese": 31,
        "upright_bass": 32,
        "contrebasse": 32,
        "fm_growl": 33,
        "fm growl bass": 33,
        "koto": 34,
        "banjo": 35,
        "cello": 36,
        "violoncelle": 36,
        "saxophone": 37,
        "sax": 37,
        "pan_flute": 38,
        "flute de pan": 38,
        "ocarina": 39,
        "rhodes": 40,
        "marimba": 41,
        "vibraphone": 42,
        "vocal_chop": 43,
        "vocal chop": 43,
        "choir": 43,
        "downlifter": 44,
        "fall": 44,
        "impact": 45,
        "boom": 45,
        "sub_drop": 46,
        "sub drop": 46,
        "whoosh": 47,
        "braam": 48,
        "glitch": 49,
        "stutter": 49,
        "laser": 50,
        "zap": 50,
        "tape_stop": 51,
        "tape stop": 51,
        "vinyl_crackle": 52,
        "vinyl crackle": 52,
        "ambience": 53,
        "drone": 53,
        "alarm": 54,
        "siren": 54,
        "radio_static": 55,
        "radio static": 55,
        "camera_shutter": 56,
        "camera shutter": 56,
        "heartbeat": 57,
        "thunder": 58,
        "storm": 58,
        "rain": 59,
        "water drop": 59,
    }
    return name_map.get(val, 0)


def encode_prompt_conditioning(
    prompt: str,
    genre: str,
    duration_ms: int,
    locked_sub_hz: float = 0.0,
    text_embedding: np.ndarray | None = None,
    sound_type: int | str = 0,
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

    # [35..40] encodage V.1/V.2 soundType (0.0 en V.0 Kick pour rétrocompatibilité)
    sound_type_id = parse_sound_type_id(sound_type)
    sound_type_slots = {1: 35, 2: 36, 5: 39, 6: 37, 7: 38}
    melodic_v2_codes = {
        8: 0.20,   # Bell
        9: 0.33,   # Flute traversiere
        10: 0.46,  # Harpe
        11: 0.59,  # Violon
        12: 0.72,  # Piano
        13: 0.86,  # Guitare
        14: 0.78,  # Accordeon
        15: 0.86,  # Riser (VFX)
        16: 0.93,  # Trompette (Vent)
        17: 1.00,  # Noise / Texture (VFX)
        3: 0.28,   # Synth Lead (V3)
        4: 0.36,   # Vocal EN (V3)
        18: 0.44,  # Synth Pad (V3)
        19: 0.52,  # Synth Stab (V3)
        20: 0.60,  # Synth Acid (V3)
        21: 0.68,  # Synth Brass (V3)
        22: 0.76,  # Keys Pluck (V3)
        23: 0.84,  # Vocal FR (V3)
    }
    if sound_type_id in sound_type_slots:
        vec[sound_type_slots[sound_type_id]] = 1.0
    elif sound_type_id in melodic_v2_codes:
        vec[40] = melodic_v2_codes[sound_type_id]
    elif 24 <= sound_type_id <= 59:
        vec[40] = 0.02 + 0.96 * (float(sound_type_id - 24) / 35.0)

    for ext_idx, synonyms in enumerate(EXTENDED_KEYWORD_GROUPS):
        if any(word in norm_prompt for word in synonyms):
            vec[41 + ext_idx] = 1.0

    if text_embedding is not None and text_embedding.shape[-1] == TEXT_EMBED_DIM:
        emb = np.asarray(text_embedding, dtype=np.float32).reshape(TEXT_EMBED_DIM)
        norm = float(math.sqrt(float(np.sum(emb * emb))))
        if norm > 1e-6:
            emb = emb / np.float32(norm)
    else:
        token_ids, _ = tokenize_prompt_for_text_encoder(prompt, genre)
        emb = compute_fallback_text_embedding(token_ids)

    vec[64:128] = emb
    return vec
