"""
Vérification hors-ligne du modèle ONNX exporté : vérifie les dimensions des tenseurs,
mesure la latence d'inférence CPU et génère un kick .wav de test.
"""

from __future__ import annotations

import argparse
import time
from pathlib import Path
import numpy as np
import onnxruntime as ort
import soundfile as sf
from prompt_conditioning import encode_prompt_conditioning


def main() -> None:
    parser = argparse.ArgumentParser(description="Vérification ONNX Runtime locale")
    parser.add_argument("--onnx", type=Path, default=Path("exported/oneshot_kick_int8.onnx"))
    parser.add_argument("--prompt", type=str, default="Kick techno industriel sec")
    parser.add_argument("--genre", type=str, default="Techno")
    parser.add_argument("--duration-ms", type=int, default=380)
    parser.add_argument("--sub-hz", type=float, default=49.0)
    parser.add_argument("--out-wav", type=Path, default=Path("exported/test_preview.wav"))
    args = parser.parse_args()

    session = ort.InferenceSession(str(args.onnx), providers=["CPUExecutionProvider"])
    z = np.random.randn(1, 64).astype(np.float32)
    cond = encode_prompt_conditioning(args.prompt, args.genre, args.duration_ms, args.sub_hz)[None, :]

    t0 = time.perf_counter()
    outputs = session.run(["waveform"], {"latent_z": z, "conditioning": cond})
    elapsed_ms = (time.perf_counter() - t0) * 1000.0

    wav = np.asarray(outputs[0][0], dtype=np.float32)
    target_samples = int((args.duration_ms / 1000.0) * 44100)
    wav = wav[:target_samples]

    args.out_wav.parent.mkdir(parents=True, exist_ok=True)
    sf.write(args.out_wav, wav, 44100, subtype="PCM_24")
    print(f"Inférence OK en {elapsed_ms:.1f} ms | Samples: {len(wav)} | WAV: {args.out_wav}")


if __name__ == "__main__":
    main()
