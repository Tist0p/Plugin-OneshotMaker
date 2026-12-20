"""
Export des modèles PyTorch vers ONNX + quantification dynamique INT8 :
1. Générateur audio GAN (oneshot_kick_int8.onnx)
2. Encodeur texte léger (oneshot_text_encoder_int8.onnx, si présent)
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import torch
from onnxruntime.quantization import QuantType, quantize_dynamic

from prompt_conditioning import MAX_TEXT_TOKENS
from text_encoder import LightweightPromptTextEncoder
from train_kick_model import CompactKickGenerator, StudioKickGANGenerator


def export_audio_generator(ckpt_path: Path, out_dir: Path, arch_override: str = "auto") -> Path:
    fp32_path = out_dir / "oneshot_kick_fp32.onnx"
    int8_path = out_dir / "oneshot_kick_int8.onnx"

    arch = arch_override
    state_dict = None
    model_cfg: dict = {}
    if ckpt_path.exists():
        loaded = torch.load(ckpt_path, map_location="cpu")
        if isinstance(loaded, dict) and "state_dict" in loaded:
            state_dict = loaded["state_dict"]
            model_cfg = loaded.get("model_cfg", {}) or {}
            if arch == "auto":
                arch = loaded.get("arch", "gan_mrf_film")
        else:
            state_dict = loaded
            if arch == "auto":
                arch = "compact"
    elif arch == "auto":
        arch = "gan_mrf_film"

    if arch == "compact":
        model = CompactKickGenerator()
    else:
        base_ch = int(model_cfg.get("base_ch", 256 if (state_dict and "init_proj.2.weight" in state_dict and state_dict["init_proj.2.weight"].shape[0] == 256 * 133) else 192))
        mrf_kernels = tuple(model_cfg.get("mrf_kernels", (3, 7, 11) if base_ch == 256 else (3, 7)))
        model = StudioKickGANGenerator(base_ch=base_ch, mrf_kernels=mrf_kernels)
    if state_dict is not None:
        model.load_state_dict(state_dict)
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
        opset_version=18,
    )

    # Quantification dynamique INT8 limitee aux couches lineaires (MatMul/Gemm) :
    # les couches Conv1d/ConvTranspose1d audio restent en FP32 pour preserver
    # la nettete des hautes frequences et eviter la bouillie grave.
    quantize_dynamic(
        model_input=str(fp32_path),
        model_output=str(int8_path),
        weight_type=QuantType.QInt8,
        op_types_to_quantize=["MatMul", "Gemm"],
    )
    supported_types = model_cfg.get("supported_sound_types", [0])
    if not isinstance(supported_types, list) or not supported_types:
        supported_types = [0]
    supported_types = sorted({int(t) for t in supported_types})
    multi_instrument = bool(model_cfg.get("multi_instrument", len(supported_types) > 1 or any(t != 0 for t in supported_types)))

    meta_path = out_dir / "oneshot_model_meta.json"
    meta_payload = {
        "arch": arch,
        "multi_instrument": multi_instrument,
        "supported_sound_types": supported_types,
        "allow_non_kick_onnx": False,
    }
    meta_path.write_text(json.dumps(meta_payload, indent=2) + "\n", encoding="utf-8")
    print(f"Export ONNX audio ({arch}, multi={multi_instrument}, types={supported_types}) terminé : {int8_path}")
    print(f"Métadonnées écrites : {meta_path}")
    return int8_path


def export_text_encoder(text_ckpt_path: Path, out_dir: Path) -> Path:
    fp32_path = out_dir / "oneshot_text_encoder_fp32.onnx"
    int8_path = out_dir / "oneshot_text_encoder_int8.onnx"

    encoder = LightweightPromptTextEncoder()
    if text_ckpt_path.exists():
        encoder.load_state_dict(torch.load(text_ckpt_path, map_location="cpu"))
    encoder.eval()

    dummy_ids = torch.ones((1, MAX_TEXT_TOKENS), dtype=torch.long)
    dummy_mask = torch.ones((1, MAX_TEXT_TOKENS), dtype=torch.float32)

    torch.onnx.export(
        encoder,
        (dummy_ids, dummy_mask),
        fp32_path,
        input_names=["token_ids", "attention_mask"],
        output_names=["text_embedding"],
        dynamic_axes={
            "token_ids": {0: "batch"},
            "attention_mask": {0: "batch"},
            "text_embedding": {0: "batch"},
        },
        opset_version=18,
    )

    quantize_dynamic(
        model_input=str(fp32_path),
        model_output=str(int8_path),
        weight_type=QuantType.QInt8,
    )
    print(f"Export ONNX encodeur texte terminé : {int8_path}")
    return int8_path


def main() -> None:
    parser = argparse.ArgumentParser(description="Export & quantification ONNX (Audio + Texte)")
    parser.add_argument("--ckpt", type=Path, default=Path("checkpoints/kick_gen.pt"))
    parser.add_argument("--text-ckpt", type=Path, default=Path("checkpoints/text_encoder.pt"))
    parser.add_argument("--arch", choices=("auto", "gan", "compact"), default="auto")
    parser.add_argument("--out-dir", type=Path, default=Path("exported"))
    parser.add_argument("--skip-text", action="store_true")
    args = parser.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)
    arch_choice = "gan_mrf_film" if args.arch == "gan" else args.arch
    export_audio_generator(args.ckpt, args.out_dir, arch_override=arch_choice)

    if not args.skip_text and args.text_ckpt.exists():
        export_text_encoder(args.text_ckpt, args.out_dir)
    elif not args.skip_text:
        print(f"Info : {args.text_ckpt} absent, export d'un encodeur texte initialisé pour tests ONNX.")
        export_text_encoder(args.text_ckpt, args.out_dir)


if __name__ == "__main__":
    main()
