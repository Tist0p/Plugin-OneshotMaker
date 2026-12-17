"""
Entraînement PyTorch du générateur audio one-shot conditionné avec
Multi-Resolution STFT Loss + blocs résiduels dilatés Conv1D + encodage
local partagé avec le plugin C++.
"""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import soundfile as sf
import torch
import torch.nn as nn
from torch.utils.data import DataLoader, Dataset
from losses import MultiResolutionSTFTLoss
from prompt_conditioning import encode_prompt_conditioning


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
        cond_np = encode_prompt_conditioning(
            prompt=item.get("prompt", "kick"),
            genre=item.get("genre", "Techno"),
            duration_ms=int(item.get("duration_ms", 380)),
            locked_sub_hz=float(item.get("sub_hz", 50.0)),
        )
        return waveform, torch.from_numpy(cond_np)


class ResidualDilatedBlock(nn.Module):
    def __init__(self, channels: int, dilation: int) -> None:
        super().__init__()
        self.net = nn.Sequential(
            nn.LeakyReLU(0.2),
            nn.Conv1d(channels, channels, kernel_size=5, padding=2 * dilation, dilation=dilation),
            nn.LeakyReLU(0.2),
            nn.Conv1d(channels, channels, kernel_size=3, padding=1),
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        return x + self.net(x)


class CompactKickGenerator(nn.Module):
    """
    Générateur compact avec raffinement résiduel multi-échelle pour l'inférence C++ ONNX.
    Entrées : latent_z [B, 64] + conditioning [B, 128]
    Sortie  : waveform [B, 52920] (1.20 s @ 44.1 kHz)
    """

    def __init__(self, latent_dim: int = 64, cond_dim: int = 128, out_samples: int = 52920) -> None:
        super().__init__()
        self.proj = nn.Sequential(
            nn.Linear(latent_dim + cond_dim, 512),
            nn.SiLU(),
            nn.Linear(512, 256 * 133),
            nn.SiLU(),
        )
        self.decoder = nn.Sequential(
            nn.ConvTranspose1d(256, 128, kernel_size=16, stride=8, padding=4),
            ResidualDilatedBlock(128, dilation=1),
            nn.ConvTranspose1d(128, 64, kernel_size=16, stride=5, padding=6),
            ResidualDilatedBlock(64, dilation=3),
            nn.ConvTranspose1d(64, 32, kernel_size=10, stride=5, padding=3),
            ResidualDilatedBlock(32, dilation=5),
            nn.ConvTranspose1d(32, 1, kernel_size=6, stride=2, padding=2),
            nn.Tanh(),
        )
        self.out_samples = out_samples

    def forward(self, z: torch.Tensor, cond: torch.Tensor) -> torch.Tensor:
        x = torch.cat([z, cond], dim=-1)
        h = self.proj(x).view(-1, 256, 133)
        wav = self.decoder(h).squeeze(1)
        return wav[:, : self.out_samples]


def main() -> None:
    parser = argparse.ArgumentParser(description="Entraînement local générateur One-Shot")
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    parser.add_argument("--epochs", type=int, default=40)
    parser.add_argument("--batch-size", type=int, default=16)
    parser.add_argument("--out-ckpt", type=Path, default=Path("checkpoints/kick_gen.pt"))
    args = parser.parse_args()

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    dataset = OneShotKickDataset(args.manifest)
    loader = DataLoader(dataset, batch_size=args.batch_size, shuffle=True, drop_last=False)

    model = CompactKickGenerator().to(device)
    optimizer = torch.optim.AdamW(model.parameters(), lr=3e-4, weight_decay=1e-4)
    scheduler = torch.optim.lr_scheduler.CosineAnnealingLR(optimizer, T_max=max(1, args.epochs))

    l1_loss = nn.L1Loss()
    stft_loss = MultiResolutionSTFTLoss().to(device)

    for epoch in range(1, args.epochs + 1):
        model.train()
        total_loss = 0.0
        for wav, cond in loader:
            wav, cond = wav.to(device), cond.to(device)
            z = torch.randn(wav.size(0), 64, device=device)
            pred = model(z, cond)

            loss = l1_loss(pred, wav) + 0.65 * stft_loss(pred, wav)
            optimizer.zero_grad()
            loss.backward()
            torch.nn.utils.clip_grad_norm_(model.parameters(), 1.0)
            optimizer.step()
            total_loss += float(loss.item())

        scheduler.step()
        print(f"Epoch {epoch}/{args.epochs} - Loss: {total_loss / max(1, len(loader)):.5f}")

    args.out_ckpt.parent.mkdir(parents=True, exist_ok=True)
    torch.save(model.state_dict(), args.out_ckpt)
    print(f"Checkpoint sauvegardé : {args.out_ckpt}")


if __name__ == "__main__":
    main()
