"""
Pertes audio perceptuelles et adversariales pour la synthèse GAN de one-shots :
- Multi-Resolution STFT Loss (transitoires rapides + définition spectrale)
- Sub-Bass Energy Loss (stabilité et précision harmonique 30–120 Hz)
- Multi-Window Envelope Loss (tenue temporelle / tail decay)
- Pertes LSGAN + Feature Matching + Régularisation de diversité latente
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
            (256, 64, 256),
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


class SubBassEnergyLoss(nn.Module):
    """Compare le spectre basse fréquence (25–140 Hz) uniquement sur les instruments graves (Kick/Bass/Tom)."""

    def __init__(self, sample_rate: int = 44100, n_fft: int = 8192) -> None:
        super().__init__()
        self.n_fft = n_fft
        freqs = torch.fft.rfftfreq(n_fft, d=1.0 / sample_rate)
        self.register_buffer("sub_mask", (freqs >= 25.0) & (freqs <= 140.0), persistent=False)

    def forward(
        self,
        pred: torch.Tensor,
        target: torch.Tensor,
        sample_mask: torch.Tensor | None = None,
    ) -> torch.Tensor:
        seg_len = min(pred.shape[-1], self.n_fft)
        p_fft = torch.abs(torch.fft.rfft(pred[:, :seg_len], n=self.n_fft))[:, self.sub_mask]
        t_fft = torch.abs(torch.fft.rfft(target[:, :seg_len], n=self.n_fft))[:, self.sub_mask]
        per_item = F.l1_loss(torch.log1p(p_fft), torch.log1p(t_fft), reduction="none").mean(dim=-1)
        if sample_mask is None:
            return per_item.mean()
        m = sample_mask.float()
        if m.sum() < 1e-6:
            return torch.tensor(0.0, device=pred.device)
        return (per_item * m).sum() / m.sum().clamp_min(1e-6)


class EnvelopeLoss(nn.Module):
    """Préserve l'attaque initiale et la courbe de relâchement (tight vs boomy)."""

    def forward(self, pred: torch.Tensor, target: torch.Tensor) -> torch.Tensor:
        loss = torch.tensor(0.0, device=pred.device)
        for k_size in (220, 1100):  # ~5 ms et ~25 ms @ 44.1 kHz
            p_env = F.avg_pool1d(pred.abs().unsqueeze(1), kernel_size=k_size, stride=k_size // 2)
            t_env = F.avg_pool1d(target.abs().unsqueeze(1), kernel_size=k_size, stride=k_size // 2)
            loss = loss + F.l1_loss(p_env, t_env)
        return 0.5 * loss


class HighFreqTiltLoss(nn.Module):
    """
    Contrôle la brillance (> 3 kHz) pour tous les instruments via matching spectral log.
    La pénalité de ratio excess_hf (contre le grésillement sur les sub/kicks) est
    strictement limitée aux Kicks (kick_mask) pour éviter d'écraser les aigus des
    flûtes, violons, pianos, guitares, cloches, snares et cymbales !
    """

    def __init__(self, sample_rate: int = 44100, cutoff_hz: float = 3000.0, n_fft: int = 4096) -> None:
        super().__init__()
        self.n_fft = n_fft
        freqs = torch.fft.rfftfreq(n_fft, d=1.0 / sample_rate)
        self.register_buffer("hf_mask", freqs >= cutoff_hz, persistent=False)
        self.register_buffer("lf_mask", (freqs >= 30.0) & (freqs <= 240.0), persistent=False)

    def forward(
        self,
        pred: torch.Tensor,
        target: torch.Tensor,
        kick_mask: torch.Tensor | None = None,
    ) -> torch.Tensor:
        seg_len = min(pred.shape[-1], self.n_fft)
        p_fft = torch.abs(torch.fft.rfft(pred[:, :seg_len], n=self.n_fft))
        t_fft = torch.abs(torch.fft.rfft(target[:, :seg_len], n=self.n_fft))

        p_hf = p_fft[:, self.hf_mask]
        t_hf = t_fft[:, self.hf_mask]
        hf_match = F.l1_loss(torch.log1p(p_hf), torch.log1p(t_hf))

        if kick_mask is None:
            return hf_match
        km = kick_mask.float()
        if km.sum() < 1e-6:
            return hf_match

        p_ratio = p_hf.mean(dim=-1) / (p_fft[:, self.lf_mask].mean(dim=-1) + 1e-3)
        t_ratio = t_hf.mean(dim=-1) / (t_fft[:, self.lf_mask].mean(dim=-1) + 1e-3)
        excess_per_item = F.relu(p_ratio - t_ratio * 1.15)
        excess_hf = (excess_per_item * km).sum() / km.sum().clamp_min(1e-6)
        return hf_match + 0.45 * excess_hf


class LogMelSpectrogramLoss(nn.Module):
    """
    Perte perceptuelle Log-Mel multi-bandes (80 bandes, 60 Hz – 12 kHz) sans torchaudio.
    Essentielle pour la fidélité des formants vocaux (250 Hz – 4.5 kHz) et la clarté des consonnes.
    """

    def __init__(
        self,
        sample_rate: int = 44100,
        n_fft: int = 1024,
        hop_length: int = 256,
        n_mels: int = 80,
        f_min: float = 60.0,
        f_max: float = 12000.0,
    ) -> None:
        super().__init__()
        self.n_fft = n_fft
        self.hop_length = hop_length
        self.register_buffer("window", torch.hann_window(n_fft), persistent=False)
        self.register_buffer("mel_fb", self._build_mel_filterbank(sample_rate, n_fft, n_mels, f_min, f_max), persistent=False)

        # Pondération accrue sur la zone intelligible des formants humains (250..4500 Hz)
        mel_min = self._hz_to_mel(f_min)
        mel_max = self._hz_to_mel(f_max)
        mel_centers = torch.linspace(mel_min, mel_max, n_mels)
        hz_centers = 700.0 * (torch.pow(10.0, mel_centers / 2595.0) - 1.0)
        weights = torch.where((hz_centers >= 250.0) & (hz_centers <= 4500.0), torch.tensor(1.35), torch.tensor(0.90))
        self.register_buffer("band_weights", weights.view(1, n_mels, 1), persistent=False)

    @staticmethod
    def _hz_to_mel(hz: float) -> float:
        import math
        return 2595.0 * math.log10(1.0 + hz / 700.0)

    @classmethod
    def _build_mel_filterbank(
        cls,
        sr: int,
        n_fft: int,
        n_mels: int,
        f_min: float,
        f_max: float,
    ) -> torch.Tensor:
        n_freqs = n_fft // 2 + 1
        mel_pts = torch.linspace(cls._hz_to_mel(f_min), cls._hz_to_mel(min(f_max, sr * 0.49)), n_mels + 2)
        hz_pts = 700.0 * (torch.pow(10.0, mel_pts / 2595.0) - 1.0)
        fft_freqs = torch.linspace(0.0, sr * 0.5, n_freqs)
        fb = torch.zeros(n_mels, n_freqs)
        for m in range(n_mels):
            f_left, f_center, f_right = hz_pts[m], hz_pts[m + 1], hz_pts[m + 2]
            up = (fft_freqs - f_left) / (f_center - f_left).clamp_min(1e-6)
            down = (f_right - fft_freqs) / (f_right - f_center).clamp_min(1e-6)
            fb[m] = torch.clamp(torch.minimum(up, down), min=0.0)
        # Normalisation énergétique Slaney-like légère
        enorm = 2.0 / (hz_pts[2:] - hz_pts[:-2]).clamp_min(1.0)
        fb = fb * enorm.unsqueeze(1)
        return fb

    def _log_mel(self, wav: torch.Tensor) -> torch.Tensor:
        win = self.window.to(wav.device)
        fb = self.mel_fb.to(wav.device)
        spec = torch.stft(
            wav,
            n_fft=self.n_fft,
            hop_length=self.hop_length,
            win_length=self.n_fft,
            window=win,
            return_complex=True,
        )
        mag = torch.abs(spec).clamp_min(1e-6)
        mel = torch.matmul(fb, mag)
        return torch.log(mel.clamp_min(1e-5))

    def forward(
        self,
        pred: torch.Tensor,
        target: torch.Tensor,
        sample_mask: torch.Tensor | None = None,
    ) -> torch.Tensor:
        p_mel = self._log_mel(pred)
        t_mel = self._log_mel(target)
        bw = self.band_weights.to(pred.device)
        per_item = (torch.abs(p_mel - t_mel) * bw).mean(dim=(1, 2))
        if sample_mask is None:
            return per_item.mean()
        m = sample_mask.float()
        if m.sum() < 1e-6:
            return torch.tensor(0.0, device=pred.device)
        return (per_item * m).sum() / m.sum().clamp_min(1e-6)


def discriminator_adversarial_loss(
    disc_real_outputs: list[torch.Tensor],
    disc_generated_outputs: list[torch.Tensor],
) -> torch.Tensor:
    loss = torch.tensor(0.0, device=disc_real_outputs[0].device)
    for dr, dg in zip(disc_real_outputs, disc_generated_outputs):
        r_loss = torch.mean((1.0 - dr) ** 2)
        g_loss = torch.mean(dg ** 2)
        loss = loss + (r_loss + g_loss)
    return loss / max(1, len(disc_real_outputs))


def generator_adversarial_loss(disc_outputs: list[torch.Tensor]) -> torch.Tensor:
    loss = torch.tensor(0.0, device=disc_outputs[0].device)
    for dg in disc_outputs:
        loss = loss + torch.mean((1.0 - dg) ** 2)
    return loss / max(1, len(disc_outputs))


def feature_matching_loss(
    fmap_real: list[list[torch.Tensor]],
    fmap_gen: list[list[torch.Tensor]],
) -> torch.Tensor:
    loss = torch.tensor(0.0, device=fmap_gen[0][0].device)
    count = 0
    for dr_feats, dg_feats in zip(fmap_real, fmap_gen):
        for r_f, g_f in zip(dr_feats, dg_feats):
            loss = loss + F.l1_loss(g_f, r_f.detach())
            count += 1
    return loss / max(1, count)


def latent_diversity_loss(
    wav_a: torch.Tensor,
    wav_b: torch.Tensor,
    z_a: torch.Tensor,
    z_b: torch.Tensor,
    target_ratio: float = 0.08,
) -> torch.Tensor:
    """
    Empêche l'effondrement modal sur latent_z : pénalise si deux graines distinctes
    produisent exactement le même signal pour un même prompt.
    """
    wav_diff = torch.mean(torch.abs(wav_a - wav_b), dim=-1)
    z_dist = torch.mean(torch.abs(z_a - z_b), dim=-1).clamp_min(1e-4)
    ratio = wav_diff / z_dist
    return torch.mean(F.relu(target_ratio - ratio))


def weighted_l1_loss(
    pred: torch.Tensor,
    target: torch.Tensor,
    weights: torch.Tensor,
) -> torch.Tensor:
    """Perte L1 pondérée par les notes humaines positives."""
    w = weights.clamp_min(0.0)
    denom = w.sum().clamp_min(1e-6)
    per_sample = torch.mean(torch.abs(pred - target), dim=-1)
    return torch.sum(per_sample * w) / denom


def feedback_repulsion_loss(
    pred: torch.Tensor,
    rejected_audio: torch.Tensor,
    repulsion_weights: torch.Tensor,
    time_margin: float = 0.16,
    spec_margin: float = 1.10,
) -> torch.Tensor:
    """
    Éloigne le générateur des rendus mal notés (1★/2★) en domaine temporel
    et spectral (magnitude log-FFT) tout en restant borné pour préserver la stabilité.
    """
    w = repulsion_weights.clamp_min(0.0)
    denom = w.sum().clamp_min(1e-6)

    wave_dist = torch.mean(torch.abs(pred - rejected_audio), dim=-1)
    wave_penalty = F.relu(time_margin - wave_dist)

    seg_len = min(pred.shape[-1], 8192)
    p_mag = torch.log1p(torch.abs(torch.fft.rfft(pred[:, :seg_len], n=8192)))
    r_mag = torch.log1p(torch.abs(torch.fft.rfft(rejected_audio[:, :seg_len], n=8192)))
    spec_dist = torch.mean(torch.abs(p_mag - r_mag), dim=-1)
    spec_penalty = F.relu(spec_margin - spec_dist)

    return torch.sum((wave_penalty + 0.35 * spec_penalty) * w) / denom
