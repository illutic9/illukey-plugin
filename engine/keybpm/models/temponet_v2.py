"""TempoNetV2: Multi-Scale Inception-TCN + Dual Differentiable Tempogram (Autocorr + Comb) + 2-Layer BPM Transformer.

Input:  (B, 4, T)  — 4-band onset envelopes at 50 fps
Output: (B, 181)   — Logits over 40..220 BPM
"""
from __future__ import annotations

import math
import torch
import torch.nn as nn
import torch.nn.functional as F

from keybpm.models.temponet import BPM_MAX, BPM_MIN, NUM_BPM_CLASSES, TEMPO_FPS, DifferentiableTempogram


class MultiScaleTCNBlock(nn.Module):
    """Parallel multi-scale dilated convolutions (captures crisp transients + swing/triplet grooves)."""

    def __init__(self, in_ch: int, out_ch: int, dilation: int, dropout: float = 0.15):
        super().__init__()
        half = out_ch // 2
        self.b1 = nn.Conv1d(in_ch, half, kernel_size=3, padding=dilation, dilation=dilation, bias=False)
        self.b2 = nn.Conv1d(in_ch, out_ch - half, kernel_size=7, padding=3 * dilation, dilation=dilation, bias=False)
        self.bn1 = nn.BatchNorm1d(out_ch)
        self.conv2 = nn.Conv1d(out_ch, out_ch, kernel_size=5, padding=2 * dilation, dilation=dilation, bias=False)
        self.bn2 = nn.BatchNorm1d(out_ch)
        self.drop = nn.Dropout(dropout)
        self.skip = nn.Conv1d(in_ch, out_ch, kernel_size=1, bias=False) if in_ch != out_ch else nn.Identity()

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        h = torch.cat([self.b1(x), self.b2(x)], dim=1)
        h = F.silu(self.bn1(h))
        h = self.drop(h)
        h = self.bn2(self.conv2(h))
        return F.silu(h + self.skip(x))


class TempoNetV2(nn.Module):
    """Deeper Multi-Scale TCN + Differentiable Tempogram + 2-Layer Transformer across 181 BPM bins."""

    def __init__(self, in_bands: int = 4, tcn_ch: int = 32, d_model: int = 80, dropout: float = 0.25):
        super().__init__()
        self.stem = nn.Sequential(
            nn.Conv1d(in_bands, tcn_ch, kernel_size=7, padding=3, bias=False),
            nn.BatchNorm1d(tcn_ch),
            nn.SiLU(),
        )
        self.tcn = nn.Sequential(
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=1, dropout=dropout * 0.5),
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=2, dropout=dropout * 0.5),
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=4, dropout=dropout * 0.7),
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=8, dropout=dropout * 0.8),
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=16, dropout=dropout),
            MultiScaleTCNBlock(tcn_ch, tcn_ch, dilation=32, dropout=dropout),
        )

        self.tempogram = DifferentiableTempogram(fps=TEMPO_FPS, bpm_min=BPM_MIN, bpm_max=BPM_MAX)
        bpm_in_ch = (tcn_ch + in_bands) * 3  # (32 + 4) * 3 = 108

        self.bpm_stem = nn.Sequential(
            nn.Conv1d(bpm_in_ch, d_model, kernel_size=5, padding=2, bias=False),
            nn.BatchNorm1d(d_model),
            nn.SiLU(),
            nn.Dropout(dropout),
            nn.Conv1d(d_model, d_model, kernel_size=7, padding=3, bias=False),
            nn.BatchNorm1d(d_model),
            nn.SiLU(),
        )

        # Log-BPM sinusoidal + learned positional encoding (encodes octave relationships!)
        self.bpm_pos = nn.Parameter(torch.randn(1, NUM_BPM_CLASSES, d_model) * 0.02)
        encoder_layer = nn.TransformerEncoderLayer(
            d_model=d_model,
            nhead=4,
            dim_feedforward=d_model * 2,
            dropout=dropout,
            activation="gelu",
            batch_first=True,
            norm_first=True,
        )
        self.transformer = nn.TransformerEncoder(encoder_layer, num_layers=2)
        self.final_norm = nn.LayerNorm(d_model)

        self.head = nn.Sequential(
            nn.Conv1d(d_model, d_model // 2, kernel_size=3, padding=1),
            nn.SiLU(),
            nn.Conv1d(d_model // 2, 1, kernel_size=1),
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        act = self.tcn(self.stem(x))
        combined = torch.cat([x, act], dim=1)
        tg = self.tempogram(combined)  # (B, 108, 181)
        h = self.bpm_stem(tg).transpose(1, 2) + self.bpm_pos  # (B, 181, d_model)
        h = self.final_norm(self.transformer(h)).transpose(1, 2)  # (B, d_model, 181)
        return self.head(h).squeeze(1)  # (B, 181)
