"""
Discriminateurs adversariaux multi-échelles et multi-périodes (style HiFi-GAN
avec projection conditionnelle) pour éliminer les artefacts métalliques,
préserver le claquant transitoire et garantir le respect du prompt texte.
"""

from __future__ import annotations

import torch
import torch.nn as nn
import torch.nn.functional as F
from torch.nn.utils.parametrizations import weight_norm


class PeriodDiscriminator(nn.Module):
    """Inspecte le signal audio replié en 2D selon une période p."""

    def __init__(self, period: int, cond_dim: int = 128) -> None:
        super().__init__()
        self.period = period
        self.convs = nn.ModuleList(
            [
                weight_norm(nn.Conv2d(1, 32, (5, 1), (3, 1), padding=(2, 0))),
                weight_norm(nn.Conv2d(32, 64, (5, 1), (3, 1), padding=(2, 0))),
                weight_norm(nn.Conv2d(64, 128, (5, 1), (3, 1), padding=(2, 0))),
                weight_norm(nn.Conv2d(128, 256, (5, 1), (3, 1), padding=(2, 0))),
                weight_norm(nn.Conv2d(256, 256, (3, 1), (1, 1), padding=(1, 0))),
            ]
        )
        self.cond_proj = weight_norm(nn.Linear(cond_dim, 256))
        self.conv_post = weight_norm(nn.Conv2d(256, 1, (3, 1), (1, 1), padding=(1, 0)))

    def forward(
        self, x: torch.Tensor, cond: torch.Tensor
    ) -> tuple[torch.Tensor, list[torch.Tensor]]:
        # x: [B, 1, T]
        fmap: list[torch.Tensor] = []
        bsz, ch, t_len = x.shape
        if t_len % self.period != 0:
            n_pad = self.period - (t_len % self.period)
            x = F.pad(x, (0, n_pad), mode="reflect")
            t_len = t_len + n_pad
        x = x.view(bsz, ch, t_len // self.period, self.period)

        for layer in self.convs:
            x = F.leaky_relu(layer(x), 0.1)
            fmap.append(x)

        # Projection conditionnelle (Miyato-style) sur la carte de caractéristiques globale
        pooled = x.mean(dim=(-2, -1))  # [B, 256]
        proj_score = torch.sum(pooled * self.cond_proj(cond), dim=-1, keepdim=True)  # [B, 1]

        out = self.conv_post(x)
        fmap.append(out)
        logits = out.flatten(1) + proj_score
        return logits, fmap


class MultiPeriodDiscriminator(nn.Module):
    def __init__(self, cond_dim: int = 128, periods: tuple[int, ...] = (2, 3, 5, 7, 11)) -> None:
        super().__init__()
        self.discriminators = nn.ModuleList(
            [PeriodDiscriminator(p, cond_dim=cond_dim) for p in periods]
        )

    def forward(
        self, y: torch.Tensor, y_hat: torch.Tensor, cond: torch.Tensor
    ) -> tuple[list[torch.Tensor], list[torch.Tensor], list[list[torch.Tensor]], list[list[torch.Tensor]]]:
        if y.dim() == 2:
            y = y.unsqueeze(1)
        if y_hat.dim() == 2:
            y_hat = y_hat.unsqueeze(1)

        y_d_rs, y_d_gs, fmap_rs, fmap_gs = [], [], [], []
        for d in self.discriminators:
            r_logit, r_fmap = d(y, cond)
            g_logit, g_fmap = d(y_hat, cond)
            y_d_rs.append(r_logit)
            y_d_gs.append(g_logit)
            fmap_rs.append(r_fmap)
            fmap_gs.append(g_fmap)
        return y_d_rs, y_d_gs, fmap_rs, fmap_gs


class ScaleDiscriminator(nn.Module):
    """Discriminateur temporel 1D opérant à une échelle d'échantillonnage."""

    def __init__(self, cond_dim: int = 128) -> None:
        super().__init__()
        self.convs = nn.ModuleList(
            [
                weight_norm(nn.Conv1d(1, 32, 15, 1, padding=7)),
                weight_norm(nn.Conv1d(32, 64, 41, 4, groups=4, padding=20)),
                weight_norm(nn.Conv1d(64, 128, 41, 4, groups=16, padding=20)),
                weight_norm(nn.Conv1d(128, 256, 41, 4, groups=16, padding=20)),
                weight_norm(nn.Conv1d(256, 256, 41, 4, groups=16, padding=20)),
                weight_norm(nn.Conv1d(256, 256, 5, 1, padding=2)),
            ]
        )
        self.cond_proj = weight_norm(nn.Linear(cond_dim, 256))
        self.conv_post = weight_norm(nn.Conv1d(256, 1, 3, 1, padding=1))

    def forward(
        self, x: torch.Tensor, cond: torch.Tensor
    ) -> tuple[torch.Tensor, list[torch.Tensor]]:
        fmap: list[torch.Tensor] = []
        for layer in self.convs:
            x = F.leaky_relu(layer(x), 0.1)
            fmap.append(x)

        pooled = x.mean(dim=-1)  # [B, 256]
        proj_score = torch.sum(pooled * self.cond_proj(cond), dim=-1, keepdim=True)  # [B, 1]

        out = self.conv_post(x)
        fmap.append(out)
        logits = out.flatten(1) + proj_score
        return logits, fmap


class MultiScaleDiscriminator(nn.Module):
    def __init__(self, cond_dim: int = 128) -> None:
        super().__init__()
        self.discriminators = nn.ModuleList(
            [
                ScaleDiscriminator(cond_dim=cond_dim),
                ScaleDiscriminator(cond_dim=cond_dim),
                ScaleDiscriminator(cond_dim=cond_dim),
            ]
        )
        self.meanpools = nn.ModuleList(
            [
                nn.AvgPool1d(4, 2, padding=2),
                nn.AvgPool1d(4, 2, padding=2),
            ]
        )

    def forward(
        self, y: torch.Tensor, y_hat: torch.Tensor, cond: torch.Tensor
    ) -> tuple[list[torch.Tensor], list[torch.Tensor], list[list[torch.Tensor]], list[list[torch.Tensor]]]:
        if y.dim() == 2:
            y = y.unsqueeze(1)
        if y_hat.dim() == 2:
            y_hat = y_hat.unsqueeze(1)

        y_d_rs, y_d_gs, fmap_rs, fmap_gs = [], [], [], []
        for i, d in enumerate(self.discriminators):
            if i != 0:
                y = self.meanpools[i - 1](y)
                y_hat = self.meanpools[i - 1](y_hat)
            r_logit, r_fmap = d(y, cond)
            g_logit, g_fmap = d(y_hat, cond)
            y_d_rs.append(r_logit)
            y_d_gs.append(g_logit)
            fmap_rs.append(r_fmap)
            fmap_gs.append(g_fmap)
        return y_d_rs, y_d_gs, fmap_rs, fmap_gs
