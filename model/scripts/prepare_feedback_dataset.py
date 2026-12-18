"""
Agrège et normalise les retours humains (étoiles 1..5 + WAV produit + prompt/genre/DSP)
depuis le plugin VST3 (~/Documents/OneShotForge/feedback/feedback.jsonl)
et l'interface Web (data/human_feedback/feedback.jsonl, ou fichiers exportés .jsonl),
puis génère un manifeste prêt pour le fine-tuning IA : data/feedback_manifest.jsonl.
"""

from __future__ import annotations

import argparse
import json
import math
from pathlib import Path
import numpy as np
import soundfile as sf

from prompt_conditioning import parse_sound_type_id

TARGET_SR = 44100
TARGET_LEN = 52920  # 1.20 s @ 44.1 kHz

SOUND_TYPE_NAMES = {
    0: "kick",
    1: "snare",
    2: "hihat",
    3: "synth",
    4: "vocal",
    5: "bass",
    6: "openhat",
    7: "tom",
    8: "bell",
    9: "flute",
    10: "harp",
    11: "violin",
    12: "piano",
    13: "guitar",
    14: "accordion",
}


def rating_to_weight(rating: int) -> float:
    mapping = {
        5: 1.60,
        4: 1.00,
        3: 0.35,
        2: -0.60,
        1: -1.00,
    }
    return mapping.get(rating, 0.35)


def resample_linear(audio: np.ndarray, src_sr: int, dst_sr: int) -> np.ndarray:
    if src_sr <= 0 or src_sr == dst_sr or len(audio) < 2:
        return audio
    new_len = max(1, int(round(len(audio) * (dst_sr / float(src_sr)))))
    x_old = np.linspace(0.0, 1.0, num=len(audio), dtype=np.float64)
    x_new = np.linspace(0.0, 1.0, num=new_len, dtype=np.float64)
    return np.interp(x_new, x_old, audio).astype(np.float32)


def normalize_one_shot(audio: np.ndarray, sr: int) -> np.ndarray:
    if audio.ndim > 1:
        audio = audio.mean(axis=1)
    audio = np.asarray(audio, dtype=np.float32)
    if sr != TARGET_SR:
        audio = resample_linear(audio, sr, TARGET_SR)

    peak = float(np.max(np.abs(audio))) if audio.size > 0 else 0.0
    if peak < 1e-4:
        return np.zeros(0, dtype=np.float32)
    if peak > 0.99:
        audio = audio * (0.95 / peak)

    fade_len = min(220, len(audio) // 10)
    if fade_len > 1:
        audio[-fade_len:] *= np.linspace(1.0, 0.0, fade_len, dtype=np.float32)

    out = np.zeros(TARGET_LEN, dtype=np.float32)
    copy_len = min(len(audio), TARGET_LEN)
    out[:copy_len] = audio[:copy_len]
    return out


def resolve_audio_path(entry: dict, jsonl_dir: Path) -> Path | None:
    candidates: list[Path] = []
    if entry.get("audio_file"):
        candidates.append(jsonl_dir / str(entry["audio_file"]))
    if entry.get("file"):
        candidates.append(Path(str(entry["file"])))
    for cand in candidates:
        if cand.is_file():
            return cand
    return None


def tokenize_simple(text: str) -> set[str]:
    return {
        tok
        for tok in "".join(c if c.isalnum() else " " for c in text.lower()).split()
        if len(tok) >= 2
    }


def pair_positive_with_negative(records: list[dict]) -> None:
    negatives = [r for r in records if int(r["rating"]) <= 2]
    if not negatives:
        return

    for pos in records:
        if int(pos["rating"]) < 4:
            continue
        pos_tokens = tokenize_simple(f"{pos['genre']} {pos['prompt']}")
        best_neg: dict | None = None
        best_score = -1.0
        for neg in negatives:
            if int(neg["sound_type"]) != int(pos["sound_type"]):
                continue
            neg_tokens = tokenize_simple(f"{neg['genre']} {neg['prompt']}")
            union = pos_tokens | neg_tokens
            jaccard = (len(pos_tokens & neg_tokens) / float(len(union))) if union else 0.0
            genre_bonus = 0.35 if neg["genre"].lower() == pos["genre"].lower() else 0.0
            rating_bonus = 0.25 if int(neg["rating"]) == 1 else 0.10
            score = jaccard + genre_bonus + rating_bonus
            if score > best_score:
                best_score = score
                best_neg = neg
        if best_neg is not None:
            pos["negative_file"] = best_neg["file"]
            pos["negative_rating"] = best_neg["rating"]


def main() -> None:
    default_web = Path("data/human_feedback/feedback.jsonl")
    default_vst = Path.home() / "Documents" / "OneShotForge" / "feedback" / "feedback.jsonl"

    parser = argparse.ArgumentParser(description="Prépare le dataset de feedback humain (.jsonl + WAV) pour ré-entraînement")
    parser.add_argument(
        "--inputs",
        nargs="+",
        type=Path,
        default=[default_web, default_vst],
        help="Chemins vers les fichiers feedback.jsonl (Web + VST3)",
    )
    parser.add_argument("--prepared-dir", type=Path, default=Path("data/human_feedback/prepared"))
    parser.add_argument("--out-manifest", type=Path, default=Path("data/feedback_manifest.jsonl"))
    args = parser.parse_args()

    args.prepared_dir.mkdir(parents=True, exist_ok=True)
    args.out_manifest.parent.mkdir(parents=True, exist_ok=True)

    raw_records: list[tuple[dict, Path]] = []
    seen_ids: set[str] = set()

    for jsonl_path in args.inputs:
        if not jsonl_path.is_file():
            continue
        print(f"Lecture feedback : {jsonl_path}")
        for line in jsonl_path.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            try:
                item = json.loads(line)
            except json.JSONDecodeError:
                continue
            rec_id = str(item.get("id") or f"fb_{len(raw_records)}")
            # Garde la plus récente si l'utilisateur a re-soumis la même génération
            if rec_id in seen_ids:
                raw_records = [(r, d) for (r, d) in raw_records if str(r.get("id")) != rec_id]
            seen_ids.add(rec_id)
            raw_records.append((item, jsonl_path.parent))

    prepared_records: list[dict] = []
    skipped_audio = 0

    for idx, (item, base_dir) in enumerate(raw_records):
        rating = int(item.get("rating", 0))
        if rating < 1 or rating > 5:
            continue

        wav_path = resolve_audio_path(item, base_dir)
        if wav_path is None:
            skipped_audio += 1
            continue

        try:
            audio, sr = sf.read(str(wav_path), dtype="float32")
        except Exception:
            skipped_audio += 1
            continue

        norm_audio = normalize_one_shot(audio, int(sr))
        if norm_audio.size == 0:
            skipped_audio += 1
            continue

        rec_id = "".join(c if (c.isalnum() or c in "_-") else "_" for c in str(item.get("id", f"fb_{idx}")))[:64]
        out_wav = args.prepared_dir / f"{rec_id}.wav"
        sf.write(str(out_wav), norm_audio, TARGET_SR, subtype="PCM_16")

        sound_type = parse_sound_type_id(item.get("sound_type", item.get("sound_type_name", 0)))
        dsp_params = item.get("dsp_params") if isinstance(item.get("dsp_params"), dict) else {}
        ai_base = item.get("ai_baseline_dsp_params") if isinstance(item.get("ai_baseline_dsp_params"), dict) else dsp_params

        duration_ms = int(item.get("duration_ms", dsp_params.get("duration_ms", 380)))
        sub_hz = float(item.get("sub_hz", dsp_params.get("end_freq_hz", 50.0)))

        prepared_records.append(
            {
                "id": rec_id,
                "source": item.get("source", "unknown"),
                "file": str(out_wav.resolve()),
                "original_file": str(wav_path),
                "prompt": str(item.get("prompt", "kick punchy")),
                "genre": str(item.get("genre", "Techno")),
                "sound_type": sound_type,
                "sound_type_name": item.get("sound_type_name", SOUND_TYPE_NAMES.get(sound_type, "kick")),
                "duration_ms": duration_ms,
                "sub_hz": sub_hz,
                "rating": rating,
                "rating_norm": round((rating - 1) / 4.0, 4),
                "sample_weight": rating_to_weight(rating),
                "dsp_params": dsp_params,
                "ai_baseline_dsp_params": ai_base,
            }
        )

    pair_positive_with_negative(prepared_records)

    with args.out_manifest.open("w", encoding="utf-8") as fp:
        for rec in prepared_records:
            fp.write(json.dumps(rec, ensure_ascii=False) + "\n")

    n_pos = sum(1 for r in prepared_records if r["rating"] >= 4)
    n_mid = sum(1 for r in prepared_records if r["rating"] == 3)
    n_neg = sum(1 for r in prepared_records if r["rating"] <= 2)
    n_pairs = sum(1 for r in prepared_records if "negative_file" in r)
    print(
        f"Manifeste feedback prêt : {args.out_manifest} | Total={len(prepared_records)} "
        f"(4-5★={n_pos}, 3★={n_mid}, 1-2★={n_neg}, paires comparatives={n_pairs}, audio ignorés={skipped_audio})"
    )


if __name__ == "__main__":
    main()
