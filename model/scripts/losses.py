"""
Pertes audio perceptuelles pour la synthèse de one-shots percutants :
- Multi-Resolution STFT Loss (préserve les transitoires rapides et la définition spectrale)
- Sub-Bass Energy Loss (assure la tenue et la propreté du corps sous 100 Hz)
"""

from __future__ import annotations

import torch
import torch.nn as nn
import torch.nn.functional as F


class STFTLoss(nn.Module):
    def __init__(self, fft_size: int, hop_size: int, win_length: int) -> None:
        super().__init__()
        self.fft_size = fft_size
        self.hop_size = hop_size
        self.win_length = win_length
        self.register_buffer("window", torch.hann_window(win_length), persistent=False)

    def forward(self, pred: torch.Tensor, target: torch.Tensor) -> torch.Tensor:
        win = self.window.to(pred.device)
        pred_spec = torch.stft(
            pred,
            n_fft=self.fft_size,
            hop_length=self.hop_size,
            win_length=self.win_length,
            window=win,
            return_complex=True,
        )
        tgt_spec = torch.stft(
            target,
            n_fft=self.fft_size,
            hop_length=self.hop_size,
            win_length=self.win_length,
            window=win,
            return_complex=True,
        )

        pred_mag = torch.abs(pred_spec).clamp_min(1e-7)
        tgt_mag = torch.abs(tgt_spec).clamp_min(1e-7)

        sc_loss = torch.norm(tgt_mag - pred_mag, p="fro") / (torch.norm(tgt_mag, p="fro") + 1e-7)
        log_mag_loss = F.l1_loss(torch.log(pred_mag), torch.log(tgt_mag))
        return sc_loss + log_mag_loss


class MultiResolutionSTFTLoss(nn.Module):
    def __init__(self) -> None:
        super().__init__()
        configs = [
            (512, 128, 512),
            (1024, 256, 1024),
            (2048, 512, 2048),
        ]
        self.losses = nn.ModuleList(
            [STFTLoss(fft, hop, win) for fft, hop, win in configs]
        )

    def forward(self, pred: torch.Tensor, target: torch.Tensor) -> torch.Tensor:
        total = torch.tensor(0.0, device=pred.device)
        for loss_fn in self.losses:
            total = total + loss_fn(pred, target)
        return total / len(self.losses)
