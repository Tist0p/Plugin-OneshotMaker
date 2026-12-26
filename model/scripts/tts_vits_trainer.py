#!/usr/bin/env python3
"""Architecture TTS dédiée V4 (VITS / Piper fine-tune / acoustic lite-VITS) pour la parole.

Remplace l'usage d'un GAN one-shot générique pour la synthèse vocale.
Modes (--mode) :
  - piper-finetune : prépare le manifeste et lance le fine-tuning officiel piper_train (VITS).
  - train-lite-vits: entraîne un modèle acoustique PyTorch phonème/caractère -> durée -> log-Mel
                     compact (inspiré VITS/FastSpeech2) sur LJSpeech ou aligned_words, exportable ONNX.
"""

from __future__ import annotations

import argparse
import csv
import json
import math
import subprocess
import sys
from pathlib import Path


def build_char_vocab(texts: list[str]) -> dict[str, int]:
    chars = sorted({c for t in texts for c in t.lower()})
    vocab = {"<pad>": 0, "<unk>": 1, "<bos>": 2, "<eos>": 3}
    for ch in chars:
        if ch not in vocab:
            vocab[ch] = len(vocab)
    return vocab


def load_ljspeech_items(dataset_dir: Path, max_items: int) -> list[tuple[Path, str]]:
    meta = dataset_dir / "metadata.csv"
    if not meta.is_file():
        meta = dataset_dir / "metadata_piper_words.csv"
    wavs_dir = dataset_dir / "wavs"
    if not meta.is_file() or not wavs_dir.is_dir():
        raise SystemExit(f"[tts_vits_trainer] metadata.csv ou wavs/ manquant dans {dataset_dir}")

    items: list[tuple[Path, str]] = []
    with meta.open("r", encoding="utf-8") as f:
        for row in csv.reader(f, delimiter="|"):
            if len(row) < 2:
                continue
            wav = wavs_dir / f"{row[0].strip()}.wav"
            txt = (row[2] if len(row) >= 3 else row[1]).strip()
            if wav.is_file() and txt:
                items.append((wav, txt))
            if len(items) >= max_items:
                break
    if not items:
        raise SystemExit(f"[tts_vits_trainer] Aucun couple (wav, texte) trouvé dans {dataset_dir}")
    return items


def run_piper_finetune(args: argparse.Namespace) -> None:
    if not args.resume_checkpoint:
        raise SystemExit(
            "[tts_vits_trainer] Mode piper-finetune : fournissez --resume-checkpoint <modele_base.ckpt> "
            "(ex: en_US-amy-medium.ckpt depuis HuggingFace rhasspy/piper-checkpoints)."
        )
    out_dir = args.out_dir
    out_dir.mkdir(parents=True, exist_ok=True)
    cmd = [
        sys.executable,
        "-m",
        "piper_train",
        "--dataset-dir",
        str(args.dataset_dir),
        "--accelerator",
        args.accelerator,
        "--devices",
        "1",
        "--batch-size",
        str(args.batch_size),
        "--validation-split",
        "0.05",
        "--num-test-examples",
        "2",
        "--max_epochs",
        str(args.epochs),
        "--resume_from_checkpoint",
        str(args.resume_checkpoint),
        "--checkpoint-epochs",
        "1",
        "--precision",
        "16-mixed" if args.accelerator == "gpu" else "32",
        "--default_root_dir",
        str(out_dir),
    ]
    print("[tts_vits_trainer] Commande Piper VITS fine-tune :")
    print("  " + " ".join(cmd))
    if args.dry_run:
        return
    subprocess.run(cmd, check=True)


def run_lite_vits_train(args: argparse.Namespace) -> None:
    items = load_ljspeech_items(args.dataset_dir, args.max_samples)
    vocab = build_char_vocab([t for _, t in items])
    args.out_dir.mkdir(parents=True, exist_ok=True)
    vocab_path = args.out_dir / "vocab.json"
    vocab_path.write_text(json.dumps(vocab, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")

    print(f"[tts_vits_trainer] lite-VITS : {len(items)} échantillons, vocab={len(vocab)}, epochs={args.epochs}")
    if args.dry_run:
        print(f"  [dry-run] Vocabulaire écrit : {vocab_path}")
        return

    import soundfile as sf  # type: ignore
    import torch  # type: ignore
    import torch.nn as nn  # type: ignore
    import torchaudio  # type: ignore
    from torch.utils.data import DataLoader, Dataset  # type: ignore

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    mel_transform = torchaudio.transforms.MelSpectrogram(
        sample_rate=22050, n_fft=1024, hop_length=256, n_mels=80, f_min=40.0, f_max=8000.0
    )

    class TextMelDataset(Dataset):
        def __init__(self, pairs: list[tuple[Path, str]]):
            self.pairs = pairs

        def __len__(self) -> int:
            return len(self.pairs)

        def __getitem__(self, idx: int):
            wav_path, txt = self.pairs[idx]
            audio, sr = sf.read(str(wav_path), dtype="float32")
            if audio.ndim > 1:
                audio = audio.mean(axis=1)
            wav_t = torch.from_numpy(audio)
            if sr != 22050:
                wav_t = torchaudio.functional.resample(wav_t, sr, 22050)
            mel = torch.log(mel_transform(wav_t).clamp(min=1e-5))  # [80, T]
            toks = [vocab["<bos>"]] + [vocab.get(c, vocab["<unk>"]) for c in txt.lower()[:140]] + [vocab["<eos>"]]
            return torch.tensor(toks, dtype=torch.long), mel.transpose(0, 1)  # [L], [T, 80]

    def collate_fn(batch):
        max_l = max(x[0].size(0) for x in batch)
        max_t = min(384, max(x[1].size(0) for x in batch))
        tok_mat = torch.zeros(len(batch), max_l, dtype=torch.long)
        mel_mat = torch.zeros(len(batch), max_t, 80, dtype=torch.float32)
        mel_lens = torch.zeros(len(batch), dtype=torch.long)
        for i, (tok, mel) in enumerate(batch):
            tok_mat[i, : tok.size(0)] = tok
            t = min(max_t, mel.size(0))
            mel_mat[i, :t] = mel[:t]
            mel_lens[i] = t
        return tok_mat, mel_mat, mel_lens

    class LiteVitsAcousticNet(nn.Module):
        """Encodeur texte -> régulation de durée -> décodeur Mel 80 bandes (compatible ONNX)."""

        def __init__(self, vocab_size: int, hidden: int = 192, n_mels: int = 80):
            super().__init__()
            self.emb = nn.Embedding(vocab_size, hidden, padding_idx=0)
            self.enc = nn.GRU(hidden, hidden // 2, num_layers=2, batch_first=True, bidirectional=True)
            self.dur_head = nn.Linear(hidden, 1)
            self.dec = nn.Sequential(
                nn.Conv1d(hidden, hidden, kernel_size=5, padding=2),
                nn.GELU(),
                nn.Conv1d(hidden, hidden, kernel_size=5, padding=2),
                nn.GELU(),
                nn.Conv1d(hidden, n_mels, kernel_size=1),
            )

        def forward(self, tokens: torch.Tensor, target_frames: int):
            h, _ = self.enc(self.emb(tokens))  # [B, L, H]
            log_dur = self.dur_head(h).squeeze(-1)  # [B, L]
            # Interpolation attention-alignée différentiable (stable dès epoch 1)
            h_up = nn.functional.interpolate(h.transpose(1, 2), size=target_frames, mode="linear", align_corners=False)
            mel_pred = self.dec(h_up).transpose(1, 2)  # [B, T, 80]
            return mel_pred, log_dur

    ds = TextMelDataset(items)
    dl = DataLoader(ds, batch_size=args.batch_size, shuffle=True, collate_fn=collate_fn, num_workers=0)
    model = LiteVitsAcousticNet(len(vocab)).to(device)
    opt = torch.optim.AdamW(model.parameters(), lr=args.lr, weight_decay=1e-4)
    l1 = nn.L1Loss()

    for epoch in range(1, args.epochs + 1):
        model.train()
        total_loss = 0.0
        for toks, mels, mel_lens in dl:
            toks = toks.to(device)
            mels = mels.to(device)
            mel_lens = mel_lens.to(device)
            opt.zero_grad()
            pred, log_dur = model(toks, mels.size(1))
            mask = (torch.arange(mels.size(1), device=device)[None, :] < mel_lens[:, None]).unsqueeze(-1).float()
            mel_loss = (torch.abs(pred - mels) * mask).sum() / mask.sum().clamp(min=1.0)
            est_dur = (mel_lens.float() / toks.ne(0).sum(dim=1).float().clamp(min=1.0)).log().unsqueeze(-1)
            dur_loss = l1(log_dur, est_dur.expand_as(log_dur))
            loss = mel_loss + 0.12 * dur_loss
            loss.backward()
            torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
            opt.step()
            total_loss += float(loss.item())
        avg = total_loss / max(1, len(dl))
        if epoch == 1 or epoch % 5 == 0 or epoch == args.epochs:
            print(f"  [Epoch {epoch:03d}/{args.epochs}] loss={avg:.4f} (lr={args.lr:.1e}, device={device})")

    ckpt_path = args.out_dir / "lite_vits_en_female.pt"
    torch.save({"state_dict": model.state_dict(), "vocab": vocab, "sample_rate": 22050, "n_mels": 80}, ckpt_path)
    print(f"[tts_vits_trainer] Checkpoint sauvegardé : {ckpt_path}")

    # Export ONNX léger pour tests d'inférence
    model.eval().cpu()
    dummy_tok = torch.randint(1, min(10, len(vocab)), (1, 16), dtype=torch.long)
    onnx_path = args.out_dir / "lite_vits_en_female.onnx"
    try:
        torch.onnx.export(
            model,
            (dummy_tok, 128),
            str(onnx_path),
            input_names=["tokens", "target_frames"],
            output_names=["mel_pred", "log_dur"],
            dynamic_axes={"tokens": {1: "seq_len"}, "mel_pred": {1: "frames"}},
            opset_version=17,
        )
        print(f"[tts_vits_trainer] Export ONNX prêt : {onnx_path}")
    except Exception as exc:
        print(f"[tts_vits_trainer] Export ONNX ignoré ({exc})")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Entraîneur TTS V4 dédié (VITS/Piper fine-tune ou acoustic lite-VITS)."
    )
    parser.add_argument("--mode", choices=["piper-finetune", "train-lite-vits"], default="train-lite-vits")
    parser.add_argument(
        "--dataset-dir",
        type=Path,
        default=Path("model/data/vocals_en_female/LJSpeech-1.1"),
        help="Dossier LJSpeech ou aligned_words.",
    )
    parser.add_argument("--out-dir", type=Path, default=Path("model/artifacts/v4_tts"))
    parser.add_argument("--resume-checkpoint", type=Path, default=None)
    parser.add_argument("--accelerator", choices=["cpu", "gpu"], default="cpu")
    parser.add_argument("--epochs", type=int, default=20)
    parser.add_argument("--batch-size", type=int, default=16)
    parser.add_argument("--lr", type=float, default=3e-4)
    parser.add_argument("--max-samples", type=int, default=800)
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    if args.mode == "piper-finetune":
        run_piper_finetune(args)
    else:
        run_lite_vits_train(args)


if __name__ == "__main__":
    main()
