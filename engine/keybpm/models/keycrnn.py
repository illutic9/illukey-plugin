"""KeyCRNN: Pitch-Equivariant Harmonic CNN + Bidirectional GRU (Chord-Progression & Cadence Modeling).

Why KeyCRNN complements KeyNet:
  - KeyNet (pure CNN + attention pooling) excels at global tonal/harmonic timbre.
  - KeyCRNN reads the temporal sequence of 12-pitch-class harmonic frames with a BiGRU,
    learning chord progressions (e.g., vi-IV-I-V vs i-VI-III-VII) and phrase-end cadences
    that disambiguate Relative Major vs Relative Minor!

Input:  (B, 2, 120, T)  — 2-channel Log-CQT (Full + Harmonic), 5 octaves x 24 bins/oct
Output: (B, 24) logits  — 0..11 Major (C..B), 12..23 Minor (Cm..Bm)
"""
from __future__ import annotations

import torch
import torch.nn as nn
import torch.nn.functional as F


class ConvBlock2d(nn.Module):
    def __init__(self, in_ch: int, out_ch: int, k=(3, 3), p=(1, 1), dropout: float = 0.1):
        super().__init__()
        self.net = nn.Sequential(
            nn.Conv2d(in_ch, out_ch, kernel_size=k, padding=p, bias=False),
            nn.BatchNorm2d(out_ch),
            nn.SiLU(),
            nn.Dropout2d(dropout) if dropout > 0 else nn.Identity(),
            nn.Conv2d(out_ch, out_ch, kernel_size=k, padding=p, bias=False),
            nn.BatchNorm2d(out_ch),
        )
        self.skip = (
            nn.Sequential(nn.Conv2d(in_ch, out_ch, kernel_size=1, bias=False), nn.BatchNorm2d(out_ch))
            if in_ch != out_ch
            else nn.Identity()
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        return F.silu(self.net(x) + self.skip(x))


class KeyCRNN(nn.Module):
    """Pitch-Equivariant Harmonic CRNN with BiGRU over time + Circular Pitch-Class Classifier."""

    def __init__(self, in_channels: int = 2, base_ch: int = 24, gru_hidden: int = 64, dropout: float = 0.25):
        super().__init__()
        # Stem + 3 conv stages preserving exact semitone alignment (120 -> 60 bins = 5 octaves x 12)
        self.stem = nn.Sequential(
            nn.Conv2d(in_channels, base_ch, kernel_size=(5, 5), padding=(2, 2), bias=False),
            nn.BatchNorm2d(base_ch),
            nn.SiLU(),
        )
        self.b1 = ConvBlock2d(base_ch, base_ch * 2, k=(3, 3), p=(1, 1), dropout=dropout * 0.4)
        self.p1 = nn.AvgPool2d(kernel_size=(2, 2))  # 120 -> 60 semitones, T / 2

        self.b2 = ConvBlock2d(base_ch * 2, base_ch * 3, k=(3, 3), p=(1, 1), dropout=dropout * 0.6)
        self.p2 = nn.MaxPool2d(kernel_size=(1, 2))  # 60 semitones, T / 4

        self.b3 = ConvBlock2d(base_ch * 3, base_ch * 4, k=(3, 3), p=(1, 1), dropout=dropout * 0.8)
        self.p3 = nn.MaxPool2d(kernel_size=(1, 2))  # 60 semitones, T / 8 (~0.625 fps -> chord-level steps!)

        c_feat = base_ch * 4  # 96

        # Octave-aware projection: keeps bass octaves distinct from mid/high octaves -> (B, C, 12, T')
        self.oct_proj = nn.Sequential(
            nn.Conv2d(c_feat * 5, gru_hidden, kernel_size=1, bias=False),
            nn.BatchNorm2d(gru_hidden),
            nn.SiLU(),
            nn.Dropout(dropout),
        )

        # Pitch-equivariant BiGRU: runs a shared BiGRU along time for EACH of the 12 pitch classes,
        # after mixing neighboring harmonic intervals via a circular 1D conv at every time step!
        self.step_circ = nn.Sequential(
            nn.Conv2d(gru_hidden, gru_hidden, kernel_size=(5, 1), padding=(0, 0), bias=False),
            nn.BatchNorm2d(gru_hidden),
            nn.SiLU(),
        )
        # Bidirectional GRU along time (shared across all 12 pitch classes -> 100% pitch-equivariant!)
        self.bigru = nn.GRU(
            input_size=gru_hidden,
            hidden_size=gru_hidden,
            num_layers=2,
            batch_first=True,
            bidirectional=True,
            dropout=dropout,
        )

        # Attention pooling over the BiGRU sequence -> captures intro/chorus/outro cadences
        self.attn = nn.Sequential(
            nn.Linear(gru_hidden * 2, gru_hidden),
            nn.Tanh(),
            nn.Linear(gru_hidden, 1),
        )

        # Final pitch-equivariant circular 1D conv classifier over the 12 pitch classes
        d_out = gru_hidden * 2
        self.circ_head = nn.Sequential(
            nn.Conv1d(d_out, d_out, kernel_size=5, padding=2, padding_mode="circular", bias=False),
            nn.BatchNorm1d(d_out),
            nn.SiLU(),
            nn.Dropout(dropout),
        )
        self.classifier = nn.Conv1d(d_out, 2, kernel_size=12, padding=0)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        # x: (B, 2, 120, T)
        h = self.stem(x)
        h = self.p1(self.b1(h))
        h = self.p2(self.b2(h))
        h = self.p3(self.b3(h))  # (B, C, 60, T')

        B, C, _F, T_prime = h.shape
        h = h.view(B, C, 5, 12, T_prime).reshape(B, C * 5, 12, T_prime)
        h = self.oct_proj(h)  # (B, H, 12, T')

        # Circular pad along pitch-class dim (dim=2) by 2 on each side for kernel=5
        h_pad = torch.cat([h[:, :, -2:, :], h, h[:, :, :2, :]], dim=2)  # (B, H, 16, T')
        h = self.step_circ(h_pad) + h  # (B, H, 12, T')

        # Run shared BiGRU along time for each pitch class -> (B*12, T', H)
        H_dim = h.shape[1]
        seq = h.permute(0, 2, 3, 1).reshape(B * 12, T_prime, H_dim)
        gru_out, _ = self.bigru(seq)  # (B*12, T', 2*H)

        # Temporal attention pooling + last/first cadence residual
        w = torch.softmax(self.attn(gru_out), dim=1)  # (B*12, T', 1)
        pooled = 0.65 * (gru_out * w).sum(dim=1) + 0.35 * gru_out.mean(dim=1)  # (B*12, 2*H)

        # Reshape back to (B, 2*H, 12)
        chroma = pooled.view(B, 12, -1).permute(0, 2, 1)  # (B, 2*H, 12)
        chroma = self.circ_head(chroma) + chroma

        # Circular 12-semitone template match -> (B, 2, 12) -> (B, 24)
        c_pad = torch.cat([chroma, chroma[:, :, :11]], dim=-1)  # (B, 2*H, 23)
        logits = self.classifier(c_pad).reshape(B, 24)
        return logits
