"""
Squelette d'entraînement PyTorch pour le générateur audio one-shot conditionné
(latent diffusion / flow-matching compact sur spectre complexe ou forme d'onde).
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import soundfile as sf
import torch
import torch.nn as nn
from torch.utils.data import DataLoader, Dataset


class OneShotKickDataset(Dataset):
    def __init__(self, manifest_path: Path) -> None:
        self.items = [
            json.loads(line)
            for line in manifest_path.read_text(encoding="utf-8").splitlines()
            if line.strip()
        ]

    def __len__(self) -> int:
        return len(self.items)

    def __getitem__(self, idx: int) -> tuple[torch.Tensor, torch.Tensor]:
        item = self.items[idx]
        audio, _ = sf.read(item["file"], dtype="float32")
        waveform = torch.from_numpy(audio)
        # Vecteur de conditionnement minimal : [duration_norm, sub_hz_norm, ...text_embed_placeholder]
        cond = torch.zeros(128, dtype=torch.float32)
        cond[0] = float(item["duration_ms"]) / 1200.0
        cond[1] = (float(item["sub_hz"]) - 30.0) / 60.0
        return waveform, cond


class CompactKickGenerator(nn.Module):
    """
    Architecture compacte destinée à l'inférence temps réel / quasi-instantanée en ONNX C++.
    Entrées : bruit latent z [B, 64] + vecteur conditionnement [B, 128]
    Sortie  : forme d'onde one-shot 44.1 kHz [B, 52920] (1.20 s max)
    """

    def __init__(self, latent_dim: int = 64, cond_dim: int = 128, out_samples: int = 52920) -> None:
        super().__init__()
        self.proj = nn.Sequential(
            nn.Linear(latent_dim + cond_dim, 512),
            nn.SiLU(),
            nn.Linear(512, 256 * 132),
            nn.SiLU(),
        )
        # Upsampling conv1d progressif vers 52920 samples (facteur ~400x)
        self.decoder = nn.Sequential(
            nn.ConvTranspose1d(256, 128, kernel_size=16, stride=8, padding=4),
            nn.SiLU(),
            nn.ConvTranspose1d(128, 64, kernel_size=16, stride=5, padding=6),
            nn.SiLU(),
            nn.ConvTranspose1d(64, 32, kernel_size=10, stride=5, padding=3),
            nn.SiLU(),
            nn.ConvTranspose1d(32, 1, kernel_size=6, stride=2, padding=2),
            nn.Tanh(),
        )
        self.out_samples = out_samples

    def forward(self, z: torch.Tensor, cond: torch.Tensor) -> torch.Tensor:
        x = torch.cat([z, cond], dim=-1)
        h = self.proj(x).view(-1, 256, 132)
        wav = self.decoder(h).squeeze(1)
        return wav[:, : self.out_samples]


def main() -> None:
    parser = argparse.ArgumentParser(description="Entraînement local générateur One-Shot")
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    parser.add_argument("--epochs", type=int, default=20)
    parser.add_argument("--batch-size", type=int, default=16)
    parser.add_argument("--out-ckpt", type=Path, default=Path("checkpoints/kick_gen.pt"))
    args = parser.parse_args()

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    dataset = OneShotKickDataset(args.manifest)
    loader = DataLoader(dataset, batch_size=args.batch_size, shuffle=True)

    model = CompactKickGenerator().to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=3e-4)
    l1_loss = nn.L1Loss()

    for epoch in range(1, args.epochs + 1):
        total_loss = 0.0
        for wav, cond in loader:
            wav, cond = wav.to(device), cond.to(device)
            z = torch.randn(wav.size(0), 64, device=device)
            pred = model(z, cond)
            # En production, remplacer par une perte multi-résolution STFT + adversariale (HiFi-GAN / Diffusion)
            loss = l1_loss(pred, wav)
            optimizer.zero_grad()
            loss.backward()
            optimizer.step()
            total_loss += float(loss.item())

        print(f"Epoch {epoch}/{args.epochs} - Loss: {total_loss / max(1, len(loader)):.5f}")

    args.out_ckpt.parent.mkdir(parents=True, exist_ok=True)
    torch.save(model.state_dict(), args.out_ckpt)
    print(f"Checkpoint sauvegardé : {args.out_ckpt}")


if __name__ == "__main__":
    main()
