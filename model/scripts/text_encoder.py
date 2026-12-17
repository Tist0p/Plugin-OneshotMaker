"""
Encodeur texte 100 % local et léger (Transformer compact à hachage sous-mots)
exportable en ONNX INT8 (< 5 Mo) pour enrichir le vecteur conditioning[64..127].

Contrat ONNX exact (partagé avec OnnxAudioEngine.cpp) :
  Entrées :
    - token_ids      : int64[B, 48]
    - attention_mask : float32[B, 48]
  Sortie :
    - text_embedding : float32[B, 64] (normalisé L2)
"""

from __future__ import annotations

import argparse
import json
import random
from pathlib import Path
import numpy as np
import torch
import torch.nn as nn
import torch.nn.functional as F

from prompt_conditioning import (
    EXTENDED_KEYWORD_GROUPS,
    GENRES,
    KEYWORD_GROUPS,
    MAX_TEXT_TOKENS,
    TEXT_EMBED_DIM,
    TEXT_VOCAB_SIZE,
    normalize_text,
    tokenize_prompt_for_text_encoder,
)


class MaskedSelfAttentionBlock(nn.Module):
    """Bloc d'auto-attention multi-têtes écrit en ops standards ONNX opset 17."""

    def __init__(self, dim: int = 96, num_heads: int = 4, mlp_ratio: int = 2) -> None:
        super().__init__()
        self.dim = dim
        self.num_heads = num_heads
        self.head_dim = dim // num_heads
        self.scale = self.head_dim ** -0.5

        self.norm1 = nn.LayerNorm(dim)
        self.qkv = nn.Linear(dim, dim * 3)
        self.proj = nn.Linear(dim, dim)

        self.norm2 = nn.LayerNorm(dim)
        self.mlp = nn.Sequential(
            nn.Linear(dim, dim * mlp_ratio),
            nn.GELU(),
            nn.Linear(dim * mlp_ratio, dim),
        )

    def forward(self, x: torch.Tensor, attention_mask: torch.Tensor) -> torch.Tensor:
        # x: [B, L, D], attention_mask: [B, L] (1.0 valide, 0.0 pad)
        bsz, seq_len, dim = x.shape
        h = self.norm1(x)
        qkv = self.qkv(h).view(bsz, seq_len, 3, self.num_heads, self.head_dim)
        q = qkv[:, :, 0].transpose(1, 2)  # [B, H, L, Hd]
        k = qkv[:, :, 1].transpose(1, 2)
        v = qkv[:, :, 2].transpose(1, 2)

        attn_scores = torch.matmul(q, k.transpose(-2, -1)) * self.scale
        key_mask = (1.0 - attention_mask).view(bsz, 1, 1, seq_len) * (-1e4)
        attn_probs = torch.softmax(attn_scores + key_mask, dim=-1)
        out = torch.matmul(attn_probs, v).transpose(1, 2).contiguous().view(bsz, seq_len, dim)
        x = x + self.proj(out)
        x = x + self.mlp(self.norm2(x))
        return x


class LightweightPromptTextEncoder(nn.Module):
    def __init__(
        self,
        vocab_size: int = TEXT_VOCAB_SIZE,
        max_len: int = MAX_TEXT_TOKENS,
        hidden_dim: int = 96,
        out_dim: int = TEXT_EMBED_DIM,
        num_layers: int = 2,
    ) -> None:
        super().__init__()
        self.token_emb = nn.Embedding(vocab_size, hidden_dim, padding_idx=0)
        self.pos_emb = nn.Embedding(max_len, hidden_dim)
        self.blocks = nn.ModuleList(
            [MaskedSelfAttentionBlock(dim=hidden_dim, num_heads=4, mlp_ratio=2) for _ in range(num_layers)]
        )
        self.norm_out = nn.LayerNorm(hidden_dim)
        self.pool_attn = nn.Linear(hidden_dim, 1)
        self.out_proj = nn.Sequential(
            nn.Linear(hidden_dim, out_dim),
            nn.LayerNorm(out_dim),
        )

    def forward(self, token_ids: torch.Tensor, attention_mask: torch.Tensor) -> torch.Tensor:
        bsz, seq_len = token_ids.shape
        pos_ids = torch.arange(seq_len, device=token_ids.device, dtype=torch.long).unsqueeze(0).expand(bsz, seq_len)
        x = self.token_emb(token_ids) + self.pos_emb(pos_ids)

        for blk in self.blocks:
            x = blk(x, attention_mask)

        x = self.norm_out(x)
        pool_logits = self.pool_attn(x).squeeze(-1) + (1.0 - attention_mask) * (-1e4)
        weights = torch.softmax(pool_logits, dim=-1).unsqueeze(-1)
        pooled = torch.sum(x * weights, dim=1)

        emb = self.out_proj(pooled)
        return F.normalize(emb, p=2, dim=-1)


class _TextAlignmentHead(nn.Module):
    """Tête auxiliaire utilisée uniquement à l'entraînement pour aligner les axes acoustiques."""

    def __init__(self, emb_dim: int, num_genres: int, num_tags: int) -> None:
        super().__init__()
        self.genre_head = nn.Linear(emb_dim, num_genres)
        self.tag_head = nn.Linear(emb_dim, num_tags)

    def forward(self, emb: torch.Tensor) -> tuple[torch.Tensor, torch.Tensor]:
        return self.genre_head(emb), self.tag_head(emb)


_BILINGUAL_CONCEPT_PAIRS: list[tuple[list[str], list[str]]] = [
    (["sec", "tight", "dry", "court", "snappy"], ["clean", "precis", "punchy"]),
    (["lourd", "heavy", "gras", "boomy", "808"], ["sub", "profond", "deep", "grave"]),
    (["distordu", "sature", "overdrive", "crunch"], ["industriel", "indus", "raw", "hard"]),
    (["cliquant", "claque", "click", "attaque", "snap"], ["tranchant", "pointu", "beater"]),
    (["doux", "feutre", "muffled", "soft"], ["vintage", "warm", "chaud", "analog"]),
    (["909", "tr909", "club", "punch"], ["compresse", "slam", "clean club"]),
    (["rumble", "warehouse", "berlin"], ["profond", "dark", "sombre", "sature"]),
    (["gabber", "uptempo", "hardcore", "piep"], ["distordu", "hard", "agressif"]),
    (["acoustique", "acoustic", "live", "bois", "woody"], ["naturel", "creux", "hollow"]),
    (["lo-fi", "lofi", "12-bit", "vinyl", "dusty"], ["tape", "analogique", "chaud"]),
]


def _extract_tag_targets(prompt: str, genre: str) -> tuple[int, np.ndarray]:
    all_groups = list(KEYWORD_GROUPS) + list(EXTENDED_KEYWORD_GROUPS)
    norm_p = normalize_text(prompt)
    tags = np.zeros(len(all_groups), dtype=np.float32)
    for idx, syns in enumerate(all_groups):
        if any(s in norm_p for s in syns):
            tags[idx] = 1.0

    genre_idx = 0
    norm_g = normalize_text(genre)
    for idx, g in enumerate(GENRES):
        if normalize_text(g) == norm_g:
            genre_idx = idx
            break
    return genre_idx, tags


def _build_contrastive_corpus(manifest_path: Path | None) -> list[tuple[str, str, str]]:
    """Construit des paires (prompt_a, prompt_b, genre) bilingues FR/EN + manifest réel."""
    rng = random.Random(42)
    pairs: list[tuple[str, str, str]] = []

    for g in GENRES:
        for group_a, group_b in _BILINGUAL_CONCEPT_PAIRS:
            for _ in range(18):
                w_a = rng.sample(group_a, k=min(2, len(group_a)))
                w_b = rng.sample(group_b, k=min(2, len(group_b)))
                w_a2 = rng.sample(group_a, k=min(2, len(group_a)))
                p1 = f"kick {g.lower()} {' '.join(w_a)} {' '.join(w_b)}"
                p2 = f"{' '.join(w_a2)} {' '.join(w_b)} kick {g.lower()}"
                pairs.append((p1, p2, g))

    if manifest_path is not None and manifest_path.exists():
        for line in manifest_path.read_text(encoding="utf-8").splitlines():
            if not line.strip():
                continue
            item = json.loads(line)
            p = item.get("prompt", "kick punchy")
            g = item.get("genre", "Techno")
            words = p.split()
            shuffled = words.copy()
            rng.shuffle(shuffled)
            pairs.append((p, " ".join(shuffled), g))

    return pairs


def train_text_encoder(
    manifest_path: Path | None = None,
    out_ckpt: Path = Path("checkpoints/text_encoder.pt"),
    epochs: int = 25,
    batch_size: int = 64,
    device: torch.device | None = None,
) -> LightweightPromptTextEncoder:
    if device is None:
        device = torch.device("cuda" if torch.cuda.is_available() else "cpu")

    pairs = _build_contrastive_corpus(manifest_path)
    num_tags = len(KEYWORD_GROUPS) + len(EXTENDED_KEYWORD_GROUPS)

    encoder = LightweightPromptTextEncoder().to(device)
    aux_head = _TextAlignmentHead(TEXT_EMBED_DIM, len(GENRES), num_tags).to(device)
    optimizer = torch.optim.AdamW(
        list(encoder.parameters()) + list(aux_head.parameters()),
        lr=1.5e-3,
        weight_decay=1e-4,
    )
    scheduler = torch.optim.lr_scheduler.CosineAnnealingLR(optimizer, T_max=max(1, epochs))
    rng = random.Random(1337)

    for epoch in range(1, epochs + 1):
        encoder.train()
        aux_head.train()
        rng.shuffle(pairs)
        total_loss = 0.0
        steps = 0

        for start in range(0, len(pairs), batch_size):
            batch = pairs[start : start + batch_size]
            if len(batch) < 4:
                continue

            ids1, mask1, ids2, mask2, g_targets, t_targets = [], [], [], [], [], []
            for p1, p2, genre in batch:
                i1, m1 = tokenize_prompt_for_text_encoder(p1, genre)
                i2, m2 = tokenize_prompt_for_text_encoder(p2, genre)
                gi, ti = _extract_tag_targets(f"{p1} {p2}", genre)
                ids1.append(i1)
                mask1.append(m1)
                ids2.append(i2)
                mask2.append(m2)
                g_targets.append(gi)
                t_targets.append(ti)

            t_ids1 = torch.from_numpy(np.stack(ids1)).to(device)
            t_mask1 = torch.from_numpy(np.stack(mask1)).to(device)
            t_ids2 = torch.from_numpy(np.stack(ids2)).to(device)
            t_mask2 = torch.from_numpy(np.stack(mask2)).to(device)
            t_genres = torch.tensor(g_targets, dtype=torch.long, device=device)
            t_tags = torch.from_numpy(np.stack(t_targets)).to(device)

            e1 = encoder(t_ids1, t_mask1)
            e2 = encoder(t_ids2, t_mask2)

            # Symmetric InfoNCE contrastive loss
            logits = torch.matmul(e1, e2.transpose(0, 1)) / 0.12
            labels = torch.arange(len(batch), device=device)
            contrastive = 0.5 * (F.cross_entropy(logits, labels) + F.cross_entropy(logits.T, labels))

            # Acoustic tag & genre alignment loss
            g_pred, tag_pred = aux_head(0.5 * (e1 + e2))
            tag_loss = F.binary_cross_entropy_with_logits(tag_pred, t_tags)
            genre_loss = F.cross_entropy(g_pred, t_genres)

            loss = contrastive + 1.5 * tag_loss + 0.5 * genre_loss
            optimizer.zero_grad()
            loss.backward()
            torch.nn.utils.clip_grad_norm_(encoder.parameters(), 1.0)
            optimizer.step()

            total_loss += float(loss.item())
            steps += 1

        scheduler.step()
        if epoch == 1 or epoch == epochs or epoch % 5 == 0:
            print(f"[TextEncoder] Epoch {epoch}/{epochs} - Loss: {total_loss / max(1, steps):.4f}")

    out_ckpt.parent.mkdir(parents=True, exist_ok=True)
    torch.save(encoder.state_dict(), out_ckpt)
    print(f"Checkpoint encodeur texte sauvegardé : {out_ckpt}")
    return encoder


@torch.no_grad()
def compute_text_embeddings_batch(
    encoder: LightweightPromptTextEncoder,
    prompts: list[str],
    genres: list[str],
    device: torch.device,
) -> np.ndarray:
    encoder.eval()
    ids_list, mask_list = [], []
    for p, g in zip(prompts, genres):
        ids, mask = tokenize_prompt_for_text_encoder(p, g)
        ids_list.append(ids)
        mask_list.append(mask)
    t_ids = torch.from_numpy(np.stack(ids_list)).to(device)
    t_mask = torch.from_numpy(np.stack(mask_list)).to(device)
    embs = encoder(t_ids, t_mask).cpu().numpy().astype(np.float32)
    return embs


def main() -> None:
    parser = argparse.ArgumentParser(description="Entraînement encodeur texte ONNX léger 100 % local")
    parser.add_argument("--manifest", type=Path, default=Path("data/manifest.jsonl"))
    parser.add_argument("--epochs", type=int, default=25)
    parser.add_argument("--batch-size", type=int, default=64)
    parser.add_argument("--out-ckpt", type=Path, default=Path("checkpoints/text_encoder.pt"))
    args = parser.parse_args()

    train_text_encoder(
        manifest_path=args.manifest if args.manifest.exists() else None,
        out_ckpt=args.out_ckpt,
        epochs=args.epochs,
        batch_size=args.batch_size,
    )


if __name__ == "__main__":
    main()
