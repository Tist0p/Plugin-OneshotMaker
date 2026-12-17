"""
Export du modèle PyTorch vers ONNX + quantification dynamique INT8 pour exécution
locale ultra-rapide dans le plugin VST3 C++ via ONNX Runtime.
"""

from __future__ import annotations

import argparse
from pathlib import Path
import torch
from onnxruntime.quantization import QuantType, quantize_dynamic
from train_kick_model import CompactKickGenerator


def main() -> None:
    parser = argparse.ArgumentParser(description="Export & quantification ONNX")
    parser.add_argument("--ckpt", type=Path, default=Path("checkpoints/kick_gen.pt"))
    parser.add_argument("--out-dir", type=Path, default=Path("exported"))
    args = parser.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)
    fp32_path = args.out_dir / "oneshot_kick_fp32.onnx"
    int8_path = args.out_dir / "oneshot_kick_int8.onnx"

    model = CompactKickGenerator()
    if args.ckpt.exists():
        model.load_state_dict(torch.load(args.ckpt, map_location="cpu"))
    model.eval()

    dummy_z = torch.randn(1, 64)
    dummy_cond = torch.zeros(1, 128)

    torch.onnx.export(
        model,
        (dummy_z, dummy_cond),
        fp32_path,
        input_names=["latent_z", "conditioning"],
        output_names=["waveform"],
        dynamic_axes={
            "latent_z": {0: "batch"},
            "conditioning": {0: "batch"},
            "waveform": {0: "batch"},
        },
        opset_version=17,
    )

    quantize_dynamic(
        model_input=str(fp32_path),
        model_output=str(int8_path),
        weight_type=QuantType.QInt8,
    )

    print(f"Export ONNX terminé : {int8_path}")


if __name__ == "__main__":
    main()
