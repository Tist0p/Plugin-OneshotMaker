"""
Entraînement PyTorch du générateur audio one-shot StudioKickGANGenerator :
- Architecture FiLM + Multi-Receptive-Field Fusion (MRF) inspirée HiFi-GAN
- Co-entraînement / intégration de l'encodeur texte ONNX léger (64-D)
- Phase 1 Warmup perceptuel (L1 + MR-STFT + Sub-Bass + Envelope)
- Phase 2 GAN multi-échelles (MPD + MSD conditionnés + Feature Matching + Diversité latente)
"""

from __future__ import annotations

import argparse
import json
import math
import random
from pathlib import Path
import numpy as np
import soundfile as sf
import torch
import torch.nn as nn
from torch.utils.data import DataLoader, Dataset, WeightedRandomSampler

from discriminators import MultiPeriodDiscriminator, MultiScaleDiscriminator
from losses import (
    EnvelopeLoss,
    HighFreqTiltLoss,
    LogMelSpectrogramLoss,
    MultiResolutionSTFTLoss,
    SubBassEnergyLoss,
    discriminator_adversarial_loss,
    feature_matching_loss,
    feedback_repulsion_loss,
    generator_adversarial_loss,
    latent_diversity_loss,
    weighted_l1_loss,
)
from prompt_conditioning import encode_prompt_conditioning, parse_sound_type_id
from text_encoder import (
    LightweightPromptTextEncoder,
    compute_text_embeddings_batch,
    train_text_encoder,
)


class OneShotKickDataset(Dataset):
    def __init__(
        self,
        manifest_path: Path | None,
        text_encoder: LightweightPromptTextEncoder | None = None,
        device: torch.device = torch.device("cpu"),
        augment: bool = True,
        feedback_manifest_path: Path | None = None,
        feedback_oversample: int = 4,
    ) -> None:
        self.items: list[dict] = []
        if manifest_path is not None and manifest_path.exists():
            self.items.extend(
                json.loads(line)
                for line in manifest_path.read_text(encoding="utf-8").splitlines()
                if line.strip()
            )
        if feedback_manifest_path is not None and feedback_manifest_path.exists():
            fb_items = [
                json.loads(line)
                for line in feedback_manifest_path.read_text(encoding="utf-8").splitlines()
                if line.strip()
            ]
            repeat = max(1, int(feedback_oversample))
            for _ in range(repeat):
                self.items.extend(fb_items)

        self.augment = augment

        text_embs: np.ndarray | None = None
        if text_encoder is not None and len(self.items) > 0:
            prompts = [it.get("prompt", "kick") for it in self.items]
            genres = [it.get("genre", "Techno") for it in self.items]
            text_embs = compute_text_embeddings_batch(text_encoder, prompts, genres, device)

        self.conds: list[torch.Tensor] = []
        for idx, item in enumerate(self.items):
            emb = text_embs[idx] if text_embs is not None else None
            cond_np = encode_prompt_conditioning(
                prompt=item.get("prompt", "kick"),
                genre=item.get("genre", "Techno"),
                duration_ms=int(item.get("duration_ms", 380)),
                locked_sub_hz=float(item.get("sub_hz", 50.0)),
                text_embedding=emb,
                sound_type=parse_sound_type_id(item.get("sound_type", 0)),
            )
            self.conds.append(torch.from_numpy(cond_np))

    def __len__(self) -> int:
        return len(self.items)

    def _load_wav_52920(self, file_path: str) -> torch.Tensor:
        audio, _ = sf.read(file_path, dtype="float32")
        waveform = torch.from_numpy(audio)
        if waveform.dim() > 1:
            waveform = waveform.mean(dim=-1)
        if waveform.numel() < 52920:
            pad = torch.zeros(52920 - waveform.numel(), dtype=torch.float32)
            waveform = torch.cat([waveform, pad], dim=0)
        return waveform[:52920]

    def __getitem__(self, idx: int) -> tuple[torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor, torch.Tensor]:
        item = self.items[idx]
        waveform = self._load_wav_52920(item["file"])

        if self.augment:
            gain = random.uniform(0.84, 1.03)
            waveform = waveform * gain
            if random.random() < 0.25:
                drive = random.uniform(1.05, 1.40)
                waveform = torch.tanh(waveform * drive) / math.tanh(drive)
            waveform = torch.clamp(waveform, -1.0, 1.0)

        sample_weight = float(item.get("sample_weight", 1.0))
        sound_type_id = parse_sound_type_id(item.get("sound_type", 0))
        neg_file = item.get("negative_file")
        if neg_file and Path(neg_file).is_file():
            neg_wav = self._load_wav_52920(str(neg_file))
            has_neg = 1.0
        else:
            neg_wav = torch.zeros_like(waveform)
            has_neg = 0.0

        return (
            waveform,
            self.conds[idx],
            torch.tensor(sample_weight, dtype=torch.float32),
            neg_wav,
            torch.tensor(has_neg, dtype=torch.float32),
            torch.tensor(sound_type_id, dtype=torch.long),
        )


class ResidualDilatedBlock(nn.Module):
    """Bloc résiduel historique conservé pour compatibilité CompactKickGenerator."""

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
    """Générateur V.0 initial (conservé en option --arch compact)."""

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
        h = self.proj(x).view(x.shape[0], 256, 133)
        wav = self.decoder(h).squeeze(1)
        return wav[:, : self.out_samples]


class FiLMBlock1d(nn.Module):
    """Modulation conditionnelle scale/shift par canal empêchant l'effondrement sur latent_z."""

    def __init__(self, channels: int, style_dim: int = 256) -> None:
        super().__init__()
        self.gamma_proj = nn.Linear(style_dim, channels)
        self.beta_proj = nn.Linear(style_dim, channels)

    def forward(self, x: torch.Tensor, style: torch.Tensor) -> torch.Tensor:
        gamma = self.gamma_proj(style).unsqueeze(-1)
        beta = self.beta_proj(style).unsqueeze(-1)
        return x * (1.0 + 0.5 * torch.tanh(gamma)) + 0.5 * beta


class ResBlockMRF(nn.Module):
    """Branche résiduelle dilatée (k, dilations=(1,3,5)) type HiFi-GAN."""

    def __init__(self, channels: int, kernel_size: int, dilations: tuple[int, ...] = (1, 3, 5)) -> None:
        super().__init__()
        self.convs1 = nn.ModuleList(
            [
                nn.Conv1d(
                    channels,
                    channels,
                    kernel_size,
                    stride=1,
                    dilation=d,
                    padding=((kernel_size - 1) * d) // 2,
                )
                for d in dilations
            ]
        )
        self.convs2 = nn.ModuleList(
            [
                nn.Conv1d(
                    channels,
                    channels,
                    kernel_size,
                    stride=1,
                    dilation=1,
                    padding=(kernel_size - 1) // 2,
                )
                for _ in dilations
            ]
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        for c1, c2 in zip(self.convs1, self.convs2):
            xt = torch.nn.functional.leaky_relu(x, 0.1)
            xt = c1(xt)
            xt = torch.nn.functional.leaky_relu(xt, 0.1)
            xt = c2(xt)
            x = x + xt
        return x


class MRFBlock1d(nn.Module):
    """Fusion multi-réceptive parallèle (noyaux 3, 7 par défaut) pour attaques nettes et inférence CPU rapide."""

    def __init__(self, channels: int, kernels: tuple[int, ...] = (3, 7)) -> None:
        super().__init__()
        self.branches = nn.ModuleList([ResBlockMRF(channels, k) for k in kernels])

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        out = self.branches[0](x)
        for branch in self.branches[1:]:
            out = out + branch(x)
        return out / float(len(self.branches))


class StudioKickGANGenerator(nn.Module):
    """
    Générateur HiFi-GAN multi-échelles à modulation FiLM pour one-shots haute fidélité.
    Entrées : latent_z [B, 64] + conditioning [B, 128]
    Sortie  : waveform [B, 52920] (1.20 s @ 44.1 kHz)
    """

    def __init__(
        self,
        latent_dim: int = 64,
        cond_dim: int = 128,
        out_samples: int = 52920,
        base_ch: int = 192,
        mrf_kernels: tuple[int, ...] = (3, 7),
    ) -> None:
        super().__init__()
        in_dim = latent_dim + cond_dim
        style_dim = 256
        self.base_ch = base_ch
        self.mrf_kernels = mrf_kernels

        c1 = base_ch // 2
        c2 = base_ch // 4
        c3 = base_ch // 8
        c4 = max(8, base_ch // 16)

        self.style_net = nn.Sequential(
            nn.Linear(in_dim, style_dim),
            nn.SiLU(),
            nn.Linear(style_dim, style_dim),
            nn.SiLU(),
        )
        self.init_proj = nn.Sequential(
            nn.Linear(in_dim, 512),
            nn.SiLU(),
            nn.Linear(512, base_ch * 133),
        )

        self.up1 = nn.ConvTranspose1d(base_ch, c1, kernel_size=16, stride=8, padding=4)
        self.film1 = FiLMBlock1d(c1, style_dim)
        self.mrf1 = MRFBlock1d(c1, kernels=mrf_kernels)

        self.up2 = nn.ConvTranspose1d(c1, c2, kernel_size=15, stride=5, padding=5)
        self.film2 = FiLMBlock1d(c2, style_dim)
        self.mrf2 = MRFBlock1d(c2, kernels=mrf_kernels)

        self.up3 = nn.ConvTranspose1d(c2, c3, kernel_size=15, stride=5, padding=5)
        self.film3 = FiLMBlock1d(c3, style_dim)
        self.mrf3 = MRFBlock1d(c3, kernels=mrf_kernels)

        self.up4 = nn.ConvTranspose1d(c3, c4, kernel_size=6, stride=2, padding=2)
        self.film4 = FiLMBlock1d(c4, style_dim)
        self.mrf4 = MRFBlock1d(c4, kernels=mrf_kernels)

        self.conv_post = nn.Sequential(
            nn.LeakyReLU(0.1),
            nn.Conv1d(c4, 1, kernel_size=7, padding=3),
            nn.Tanh(),
        )
        self.out_samples = out_samples

    def forward(self, z: torch.Tensor, cond: torch.Tensor) -> torch.Tensor:
        x = torch.cat([z, cond], dim=-1)
        style = self.style_net(x)
        h = self.init_proj(x).view(x.shape[0], self.base_ch, 133)

        h = self.mrf1(self.film1(self.up1(torch.nn.functional.leaky_relu(h, 0.1)), style))
        h = self.mrf2(self.film2(self.up2(torch.nn.functional.leaky_relu(h, 0.1)), style))
        h = self.mrf3(self.film3(self.up3(torch.nn.functional.leaky_relu(h, 0.1)), style))
        h = self.mrf4(self.film4(self.up4(torch.nn.functional.leaky_relu(h, 0.1)), style))

        wav = self.conv_post(h).squeeze(1)
        return wav[:, : self.out_samples]


def save_generator_checkpoint(
    model: nn.Module,
    arch: str,
    out_ckpt: Path,
    supported_sound_types: list[int] | None = None,
) -> None:
    out_ckpt.parent.mkdir(parents=True, exist_ok=True)
    types_list = sorted(set(supported_sound_types or [0]))
    payload: dict = {
        "arch": arch,
        "state_dict": model.state_dict(),
        "model_cfg": {
            "supported_sound_types": types_list,
            "multi_instrument": len(types_list) > 1 or any(t != 0 for t in types_list),
        },
    }
    if isinstance(model, StudioKickGANGenerator):
        payload["model_cfg"]["base_ch"] = model.base_ch
        payload["model_cfg"]["mrf_kernels"] = list(model.mrf_kernels)
    torch.save(payload, out_ckpt)


def main() -> None:
    parser = argparse.ArgumentParser(description="Entraînement GAN Multi-Échelles OneShot Forge (T3.2 + RLHF Feedback)")
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    parser.add_argument(
        "--feedback-manifest",
        type=Path,
        default=None,
        help="Manifeste de retours humains généré par prepare_feedback_dataset.py",
    )
    parser.add_argument("--feedback-oversample", type=int, default=4)
    parser.add_argument(
        "--init-ckpt",
        type=Path,
        default=None,
        help="Checkpoint existant à fine-tuner (ex: checkpoints/kick_gen.pt)",
    )
    parser.add_argument("--arch", choices=("gan", "compact"), default="gan")
    parser.add_argument("--epochs", type=int, default=60)
    parser.add_argument("--warmup-epochs", type=int, default=12)
    parser.add_argument("--batch-size", type=int, default=8)
    parser.add_argument("--lr-g", type=float, default=2e-4)
    parser.add_argument("--lr-d", type=float, default=2e-4)
    parser.add_argument("--text-ckpt", type=Path, default=Path("checkpoints/text_encoder.pt"))
    parser.add_argument("--train-text-encoder", action="store_true", help="Co-entraîne l'encodeur texte avant le GAN")
    parser.add_argument("--text-epochs", type=int, default=25)
    parser.add_argument("--no-augment", action="store_true")
    parser.add_argument("--priority-types", type=str, default="", help="Liste d'IDs sound_type prioritaires (ex: 4,23 pour Vocals EN/FR)")
    parser.add_argument("--priority-weight", type=float, default=1.0, help="Multiplicateur de probabilite pour --priority-types (defaut: 1.0)")
    parser.add_argument("--div-every", type=int, default=1, help="Calcule la perte de diversite z1/z2 tous les N batches (ex: 2 pour ~30%% plus rapide)")
    parser.add_argument("--mel-weight", type=float, default=1.2, help="Poids de la perte Log-Mel formantique (renforcee sur les voix EN/FR)")
    parser.add_argument("--out-ckpt", type=Path, default=Path("checkpoints/kick_gen.pt"))
    args = parser.parse_args()

    device = torch.device("cuda" if torch.cuda.is_available() else "cpu")
    print(f"Entraînement sur périphérique : {device} | Architecture : {args.arch}")

    text_encoder: LightweightPromptTextEncoder | None = None
    if args.train_text_encoder or not args.text_ckpt.exists():
        print("Préparation / entraînement de l'encodeur texte ONNX léger...")
        text_encoder = train_text_encoder(
            manifest_path=args.manifest if args.manifest.exists() else None,
            out_ckpt=args.text_ckpt,
            epochs=args.text_epochs,
            device=device,
        )
    elif args.text_ckpt.exists():
        text_encoder = LightweightPromptTextEncoder().to(device)
        text_encoder.load_state_dict(torch.load(args.text_ckpt, map_location=device))
        text_encoder.eval()
        print(f"Encodeur texte chargé depuis : {args.text_ckpt}")

    base_manifest = args.manifest if args.manifest.exists() else None
    fb_manifest = args.feedback_manifest if (args.feedback_manifest and args.feedback_manifest.exists()) else None
    dataset = OneShotKickDataset(
        base_manifest,
        text_encoder=text_encoder,
        device=device,
        augment=not args.no_augment,
        feedback_manifest_path=fb_manifest,
        feedback_oversample=args.feedback_oversample,
    )
    if len(dataset) == 0:
        raise SystemExit(
            f"Erreur : aucun échantillon chargé ({args.manifest} / {args.feedback_manifest}). "
            "Lancez generate_synthetic_seed_dataset.py, prepare_oneshots.py ou prepare_feedback_dataset.py."
        )
    sound_type_counts: dict[int, int] = {}
    for item in dataset.items:
        st_id = parse_sound_type_id(item.get("sound_type", 0))
        sound_type_counts[st_id] = sound_type_counts.get(st_id, 0) + 1
    supported_sound_types = sorted(sound_type_counts.keys())
    print(f"Instruments chargés (sound_type -> nb): {sound_type_counts}")
    priority_ids = {
        parse_sound_type_id(tok.strip())
        for tok in args.priority_types.split(",")
        if tok.strip()
    }
    priority_mult = max(0.1, float(args.priority_weight))
    if len(supported_sound_types) > 1:
        item_weights = []
        for it in dataset.items:
            st_id = parse_sound_type_id(it.get("sound_type", 0))
            base_w = 1.0 / max(1, sound_type_counts[st_id])
            if st_id in priority_ids:
                base_w *= priority_mult
            item_weights.append(base_w)
        sampler = WeightedRandomSampler(item_weights, num_samples=len(dataset), replacement=True)
        loader = DataLoader(dataset, batch_size=args.batch_size, sampler=sampler, drop_last=False)
        if priority_ids and priority_mult != 1.0:
            print(f"Echantillonnage pondere active (prioritaires={sorted(priority_ids)} x{priority_mult:.2f}).")
        else:
            print("Echantillonnage equilibre par instrument active (WeightedRandomSampler).")
    else:
        loader = DataLoader(dataset, batch_size=args.batch_size, shuffle=True, drop_last=False)

    effective_arch = args.arch
    ckpt_state: dict | None = None
    model_cfg: dict = {}

    if args.init_ckpt is not None and args.init_ckpt.exists():
        ckpt_payload = torch.load(args.init_ckpt, map_location=device)
        if isinstance(ckpt_payload, dict) and "state_dict" in ckpt_payload:
            cand_state = ckpt_payload["state_dict"]
            cand_cfg = ckpt_payload.get("model_cfg", {}) or {}
            ckpt_types = sorted({int(t) for t in cand_cfg.get("supported_sound_types", [0])})
            if set(supported_sound_types) != set(ckpt_types):
                print(
                    f"[Securite] Checkpoint {args.init_ckpt} entraine sur {ckpt_types} "
                    f"!= {supported_sound_types} : entrainement a neuf pour eviter le mode collapse !"
                )
            else:
                ckpt_state = cand_state
                model_cfg = cand_cfg
                if ckpt_payload.get("arch") == "compact":
                    effective_arch = "compact"
        else:
            if len(supported_sound_types) > 1:
                print(
                    f"[Securite] Checkpoint legacy Kick-only ignore pour l'entrainement multi-instruments "
                    f"{supported_sound_types} : entrainement a neuf !"
                )
            else:
                ckpt_state = ckpt_payload
                if isinstance(ckpt_state, dict) and "proj.0.weight" in ckpt_state:
                    effective_arch = "compact"

    if effective_arch == "compact":
        gen: nn.Module = CompactKickGenerator().to(device)
    else:
        inferred_base_ch = (
            256
            if (isinstance(ckpt_state, dict) and "init_proj.2.weight" in ckpt_state and ckpt_state["init_proj.2.weight"].shape[0] == 256 * 133)
            else 192
        )
        base_ch = int(model_cfg.get("base_ch", inferred_base_ch))
        default_kernels = (3, 7, 11) if base_ch == 256 else (3, 7)
        mrf_kernels = tuple(model_cfg.get("mrf_kernels", default_kernels))
        gen = StudioKickGANGenerator(base_ch=base_ch, mrf_kernels=mrf_kernels).to(device)

    if ckpt_state is not None:
        gen.load_state_dict(ckpt_state, strict=True)
        print(f"Poids générateur rechargés pour fine-tuning ({effective_arch}) : {args.init_ckpt}")

    l1_loss = nn.L1Loss()
    stft_loss = MultiResolutionSTFTLoss().to(device)
    mel_loss = LogMelSpectrogramLoss().to(device)
    sub_loss = SubBassEnergyLoss().to(device)
    env_loss = EnvelopeLoss().to(device)
    hf_tilt_loss = HighFreqTiltLoss().to(device)

    if effective_arch == "compact":
        opt_g = torch.optim.AdamW(gen.parameters(), lr=3e-4, weight_decay=1e-4)
        sched_g = torch.optim.lr_scheduler.CosineAnnealingLR(opt_g, T_max=max(1, args.epochs))
        for epoch in range(1, args.epochs + 1):
            gen.train()
            total_loss = 0.0
            for wav, cond, sample_weight, neg_wav, has_neg, st_ids in loader:
                wav, cond = wav.to(device), cond.to(device)
                sample_weight = sample_weight.to(device)
                neg_wav, has_neg = neg_wav.to(device), has_neg.to(device)
                st_ids = st_ids.to(device)
                z = torch.randn(wav.size(0), 64, device=device)
                pred = gen(z, cond)

                pos_mask = sample_weight > 0.0
                loss = torch.tensor(0.0, device=device)
                if torch.any(pos_mask):
                    p_pos, w_pos, wt_pos, st_pos = pred[pos_mask], wav[pos_mask], sample_weight[pos_mask], st_ids[pos_mask]
                    low_end_mask = (st_pos == 0) | (st_pos == 5) | (st_pos == 7)
                    vocal_mask = (st_pos == 4) | (st_pos == 23)
                    l1_w = torch.where(low_end_mask, wt_pos * 0.55, wt_pos * 0.08)
                    loss = (
                        weighted_l1_loss(p_pos, w_pos, l1_w)
                        + 1.6 * stft_loss(p_pos, w_pos)
                        + args.mel_weight * 0.9 * mel_loss(p_pos, w_pos)
                        + args.mel_weight * 1.1 * mel_loss(p_pos, w_pos, sample_mask=vocal_mask)
                        + 0.35 * sub_loss(p_pos, w_pos, sample_mask=low_end_mask)
                    )
                neg_mask = sample_weight < 0.0
                if torch.any(neg_mask):
                    loss = loss + 0.6 * feedback_repulsion_loss(pred[neg_mask], wav[neg_mask], -sample_weight[neg_mask])
                pair_mask = has_neg > 0.5
                if torch.any(pair_mask):
                    loss = loss + 0.4 * feedback_repulsion_loss(pred[pair_mask], neg_wav[pair_mask], has_neg[pair_mask])

                opt_g.zero_grad()
                loss.backward()
                torch.nn.utils.clip_grad_norm_(gen.parameters(), 1.0)
                opt_g.step()
                total_loss += float(loss.item())
            sched_g.step()
            print(f"[Compact] Epoch {epoch}/{args.epochs} - Loss: {total_loss / max(1, len(loader)):.5f}")
        save_generator_checkpoint(gen, "compact", args.out_ckpt, supported_sound_types=supported_sound_types)
        print(f"Checkpoint sauvegardé : {args.out_ckpt}")
        return

    mpd = MultiPeriodDiscriminator(cond_dim=128).to(device)
    msd = MultiScaleDiscriminator(cond_dim=128).to(device)

    opt_g = torch.optim.AdamW(gen.parameters(), lr=args.lr_g, betas=(0.8, 0.99), weight_decay=1e-4)
    opt_d = torch.optim.AdamW(
        list(mpd.parameters()) + list(msd.parameters()),
        lr=args.lr_d,
        betas=(0.8, 0.99),
        weight_decay=1e-4,
    )
    sched_g = torch.optim.lr_scheduler.CosineAnnealingLR(opt_g, T_max=max(1, args.epochs))
    sched_d = torch.optim.lr_scheduler.CosineAnnealingLR(opt_d, T_max=max(1, args.epochs))

    for epoch in range(1, args.epochs + 1):
        gen.train()
        mpd.train()
        msd.train()
        in_warmup = epoch <= args.warmup_epochs

        g_acc, d_acc, recon_acc = 0.0, 0.0, 0.0
        div_every = max(1, int(args.div_every))
        for step_idx, (wav, cond, sample_weight, neg_wav, has_neg, st_ids) in enumerate(loader):
            wav, cond = wav.to(device), cond.to(device)
            sample_weight = sample_weight.to(device)
            neg_wav, has_neg = neg_wav.to(device), has_neg.to(device)
            st_ids = st_ids.to(device)
            bsz = wav.size(0)
            z1 = torch.randn(bsz, 64, device=device)

            pos_mask = sample_weight > 0.0
            neg_mask = sample_weight < 0.0
            pair_mask = has_neg > 0.5

            # 1. Mise à jour des Discriminateurs (positifs -> 1, générés & négatifs 1-2★ -> 0)
            if not in_warmup:
                with torch.no_grad():
                    fake_detached = gen(z1, cond)
                loss_d = torch.tensor(0.0, device=device)
                if torch.any(pos_mask):
                    w_real, c_real, f_pos = wav[pos_mask], cond[pos_mask], fake_detached[pos_mask]
                    y_df_r, y_df_g, _, _ = mpd(w_real, f_pos, c_real)
                    y_ds_r, y_ds_g, _, _ = msd(w_real, f_pos, c_real)
                    loss_d = loss_d + discriminator_adversarial_loss(y_df_r, y_df_g) + discriminator_adversarial_loss(y_ds_r, y_ds_g)

                if torch.any(neg_mask):
                    _, y_df_bad, _, _ = mpd(wav[neg_mask], wav[neg_mask], cond[neg_mask])
                    _, y_ds_bad, _, _ = msd(wav[neg_mask], wav[neg_mask], cond[neg_mask])
                    bad_loss = 0.5 * (
                        sum(torch.mean(logit ** 2) for logit in y_df_bad) / max(1, len(y_df_bad))
                        + sum(torch.mean(logit ** 2) for logit in y_ds_bad) / max(1, len(y_ds_bad))
                    )
                    loss_d = loss_d + bad_loss

                if bsz > 1:
                    cond_wrong = torch.roll(cond, shifts=1, dims=0)
                    _, y_df_mismatch, _, _ = mpd(wav, wav, cond_wrong)
                    _, y_ds_mismatch, _, _ = msd(wav, wav, cond_wrong)
                    mismatch_loss = 0.35 * (
                        sum(torch.mean(logit ** 2) for logit in y_df_mismatch) / max(1, len(y_df_mismatch))
                        + sum(torch.mean(logit ** 2) for logit in y_ds_mismatch) / max(1, len(y_ds_mismatch))
                    )
                    loss_d = loss_d + mismatch_loss

                opt_d.zero_grad()
                loss_d.backward()
                torch.nn.utils.clip_grad_norm_(list(mpd.parameters()) + list(msd.parameters()), 1.0)
                opt_d.step()
                d_acc += float(loss_d.item())

            # 2. Mise à jour du Générateur
            pred1 = gen(z1, cond)
            do_div = (step_idx % div_every) == 0
            loss_div = torch.tensor(0.0, device=device)
            if do_div:
                z2 = torch.randn(bsz, 64, device=device)
                pred2 = gen(z2, cond)
                loss_div = 0.45 * latent_diversity_loss(pred1, pred2, z1, z2, target_ratio=0.05)

            loss_recon = torch.tensor(0.0, device=device)
            if torch.any(pos_mask):
                p_pos = pred1[pos_mask]
                w_pos = wav[pos_mask]
                wt_pos = sample_weight[pos_mask]
                st_pos = st_ids[pos_mask]
                kick_mask = st_pos == 0
                low_end_mask = (st_pos == 0) | (st_pos == 5) | (st_pos == 7)
                vocal_mask = (st_pos == 4) | (st_pos == 23)
                # Raw time-domain L1 kept light on melodic/vocal sounds so formants and high frequencies aren't averaged out
                l1_weights = torch.where(low_end_mask, wt_pos * 0.65, wt_pos * 0.06)
                mean_w = wt_pos.mean().clamp(0.35, 1.6)
                loss_recon = (
                    weighted_l1_loss(p_pos, w_pos, l1_weights)
                    + mean_w
                    * (
                        2.1 * stft_loss(p_pos, w_pos)
                        + args.mel_weight * 0.85 * mel_loss(p_pos, w_pos)
                        + args.mel_weight * 1.25 * mel_loss(p_pos, w_pos, sample_mask=vocal_mask)
                        + 0.50 * sub_loss(p_pos, w_pos, sample_mask=low_end_mask)
                        + 0.85 * env_loss(p_pos, w_pos)
                        + 0.80 * hf_tilt_loss(p_pos, w_pos, kick_mask=kick_mask)
                    )
                )

            loss_repulsion = torch.tensor(0.0, device=device)
            if torch.any(neg_mask):
                loss_repulsion = loss_repulsion + 0.75 * feedback_repulsion_loss(
                    pred1[neg_mask], wav[neg_mask], -sample_weight[neg_mask]
                )
            if torch.any(pair_mask):
                loss_repulsion = loss_repulsion + 0.45 * feedback_repulsion_loss(
                    pred1[pair_mask], neg_wav[pair_mask], has_neg[pair_mask]
                )

            if in_warmup or not torch.any(pos_mask):
                loss_g = loss_recon + loss_repulsion + loss_div
            else:
                _, y_df_g, fmap_f_r, fmap_f_g = mpd(wav[pos_mask], pred1[pos_mask], cond[pos_mask])
                _, y_ds_g, fmap_s_r, fmap_s_g = msd(wav[pos_mask], pred1[pos_mask], cond[pos_mask])
                loss_adv = generator_adversarial_loss(y_df_g) + generator_adversarial_loss(y_ds_g)
                loss_fm = 2.0 * (feature_matching_loss(fmap_f_r, fmap_f_g) + feature_matching_loss(fmap_s_r, fmap_s_g))
                loss_g = loss_recon + loss_repulsion + loss_adv + loss_fm + loss_div

            opt_g.zero_grad()
            loss_g.backward()
            torch.nn.utils.clip_grad_norm_(gen.parameters(), 1.0)
            opt_g.step()

            g_acc += float(loss_g.item())
            recon_acc += float(loss_recon.item())

        sched_g.step()
        if not in_warmup:
            sched_d.step()
        n_batches = max(1, len(loader))
        phase_tag = "Warmup" if in_warmup else "GAN"
        print(
            f"[{phase_tag}] Epoch {epoch}/{args.epochs} | "
            f"G: {g_acc / n_batches:.4f} | Recon: {recon_acc / n_batches:.4f} | D: {d_acc / n_batches:.4f}"
        )

    save_generator_checkpoint(gen, "gan_mrf_film", args.out_ckpt, supported_sound_types=supported_sound_types)
    print(f"Checkpoint GAN sauvegardé : {args.out_ckpt}")


if __name__ == "__main__":
    main()
