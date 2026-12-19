"""
Vérification hors-ligne des modèles ONNX exportés :
- Vérifie oneshot_text_encoder_int8.onnx (si présent) et les dimensions 64-D
- Vérifie oneshot_kick_int8.onnx, mesure la latence CPU et la diversité stochastique z1 vs z2
- Génère un kick .wav de test à 44.1 kHz PCM 24-bit
"""

from __future__ import annotations

import argparse
import time
from pathlib import Path
import numpy as np
import onnxruntime as ort
import soundfile as sf

from prompt_conditioning import (
    encode_prompt_conditioning,
    tokenize_prompt_for_text_encoder,
)


def main() -> None:
    parser = argparse.ArgumentParser(description="Vérification ONNX Runtime locale (Audio + Texte)")
    parser.add_argument("--onnx", type=Path, default=Path("exported/oneshot_kick_int8.onnx"))
    parser.add_argument("--text-onnx", type=Path, default=Path("exported/oneshot_text_encoder_int8.onnx"))
    parser.add_argument("--prompt", type=str, default="Kick 909 techno warehouse rumble sec et compresse")
    parser.add_argument("--genre", type=str, default="Techno")
    parser.add_argument("--sound-type", type=str, default="kick")
    parser.add_argument("--duration-ms", type=int, default=380)
    parser.add_argument("--sub-hz", type=float, default=49.0)
    parser.add_argument("--out-wav", type=Path, default=Path("exported/test_preview.wav"))
    parser.add_argument(
        "--max-low-ratio",
        type=float,
        default=1.0,
        help="Echoue si le ratio d'energie < 160 Hz depasse ce seuil (detection mode collapse kick)",
    )
    args = parser.parse_args()

    text_emb: np.ndarray | None = None
    if args.text_onnx.exists():
        text_sess = ort.InferenceSession(str(args.text_onnx), providers=["CPUExecutionProvider"])
        t_ids, t_mask = tokenize_prompt_for_text_encoder(args.prompt, args.genre)
        t0_txt = time.perf_counter()
        t_out = text_sess.run(
            ["text_embedding"],
            {"token_ids": t_ids[None, :], "attention_mask": t_mask[None, :]},
        )
        txt_ms = (time.perf_counter() - t0_txt) * 1000.0
        text_emb = np.asarray(t_out[0][0], dtype=np.float32)
        emb_norm = float(np.linalg.norm(text_emb))
        print(f"Encodeur texte ONNX OK en {txt_ms:.2f} ms | Norme L2={emb_norm:.4f}")
    else:
        print("Encodeur texte ONNX non trouvé, vérification avec repli déterministe C++/Python.")

    session = ort.InferenceSession(str(args.onnx), providers=["CPUExecutionProvider"])
    rng = np.random.default_rng(2026)
    z1 = rng.standard_normal((1, 64), dtype=np.float32)
    z2 = rng.standard_normal((1, 64), dtype=np.float32)
    cond = encode_prompt_conditioning(
        args.prompt,
        args.genre,
        args.duration_ms,
        args.sub_hz,
        text_embedding=text_emb,
        sound_type=args.sound_type,
    )[None, :]

    t0 = time.perf_counter()
    outputs1 = session.run(["waveform"], {"latent_z": z1, "conditioning": cond})
    elapsed_ms = (time.perf_counter() - t0) * 1000.0
    outputs2 = session.run(["waveform"], {"latent_z": z2, "conditioning": cond})

    wav1 = np.asarray(outputs1[0][0], dtype=np.float32)
    wav2 = np.asarray(outputs2[0][0], dtype=np.float32)
    target_samples = int((args.duration_ms / 1000.0) * 44100)
    wav1_cut = wav1[:target_samples]
    wav2_cut = wav2[:target_samples]
    div_l1 = float(np.mean(np.abs(wav1_cut - wav2_cut)))
    peak = float(np.max(np.abs(wav1_cut))) if len(wav1_cut) > 0 else 0.0

    spec = np.abs(np.fft.rfft(wav1_cut))
    freqs = np.fft.rfftfreq(len(wav1_cut), d=1.0 / 44100.0)
    energy = spec ** 2
    total_e = float(np.sum(energy)) + 1e-12
    low_ratio = float(np.sum(energy[freqs < 160.0])) / total_e
    centroid_hz = float(np.sum(freqs * spec)) / (float(np.sum(spec)) + 1e-12)

    args.out_wav.parent.mkdir(parents=True, exist_ok=True)
    sf.write(args.out_wav, wav1_cut, 44100, subtype="PCM_24")
    print(
        f"Inférence Audio ONNX [{args.sound_type}] OK en {elapsed_ms:.1f} ms | "
        f"Peak={peak:.3f} | Centroid={centroid_hz:.0f} Hz | Low<160Hz={low_ratio * 100:.1f}% | "
        f"Diversité z1/z2 (L1): {div_l1:.4f} | WAV: {args.out_wav}"
    )

    if peak < 0.02:
        raise SystemExit(f"ERREUR : sortie quasi silencieuse pour {args.sound_type} (peak={peak:.4f}).")
    if args.max_low_ratio < 1.0 and low_ratio > args.max_low_ratio:
        raise SystemExit(
            f"ERREUR : mode collapse kick detecte pour {args.sound_type} "
            f"(energie < 160 Hz = {low_ratio * 100:.1f}% > max {args.max_low_ratio * 100:.1f}%)."
        )


if __name__ == "__main__":
    main()
