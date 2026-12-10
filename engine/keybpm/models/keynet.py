"""KeyNet: Pitch-Equivariant Harmonic ResNet-SE with Octave-Aware & Temporal Attention Pooling.

Input:  (B, 2, 120, T)  — 2-channel Log-CQT (Full + Harmonic), 5 octaves x 24 bins/octave (C1..B5)
Output: (B, 24) logits  — 0..11 Major (C..B), 12..23 Minor (Cm..Bm)
"""
from __future__ import annotations

import torch
import torch.nn as nn
import torch.nn.functional as F


class SEBlock2d(nn.Module):
    """Squeeze-and-Excitation channel attention."""

    def __init__(self, channels: int, reduction: int = 8):
        super().__init__()
        mid = max(8, channels // reduction)
        self.fc1 = nn.Linear(channels, mid)
        self.fc2 = nn.Linear(mid, channels)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        s = x.mean(dim=(2, 3))
        s = torch.sigmoid(self.fc2(F.silu(self.fc1(s)))).unsqueeze(-1).unsqueeze(-1)
        return x * s


class HarmonicResBlock(nn.Module):
    """Residual block with standard local conv + optional harmonic-interval (fifth/octave) branch."""

    def __init__(self, in_ch: int, out_ch: int, dropout: float = 0.1, harmonic_dilation: int = 0):
        super().__init__()
        self.conv1 = nn.Conv2d(in_ch, out_ch, kernel_size=(3, 5), padding=(1, 2), bias=False)
        self.bn1 = nn.BatchNorm2d(out_ch)
        self.conv2 = nn.Conv2d(out_ch, out_ch, kernel_size=(3, 3), padding=(1, 1), bias=False)
        self.bn2 = nn.BatchNorm2d(out_ch)
        self.se = SEBlock2d(out_ch)
        self.drop = nn.Dropout2d(dropout) if dropout > 0 else nn.Identity()

        # Optional harmonic-interval branch (connects exact fifths/octaves along frequency axis)
        self.harm_conv = None
        if harmonic_dilation > 0:
            self.harm_conv = nn.Sequential(
                nn.Conv2d(
                    out_ch,
                    out_ch,
                    kernel_size=(3, 1),
                    padding=(harmonic_dilation, 0),
                    dilation=(harmonic_dilation, 1),
                    groups=out_ch,
                    bias=False,
                ),
                nn.BatchNorm2d(out_ch),
            )

        self.shortcut = (
            nn.Sequential(
                nn.Conv2d(in_ch, out_ch, kernel_size=1, bias=False),
                nn.BatchNorm2d(out_ch),
            )
            if in_ch != out_ch
            else nn.Identity()
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        h = F.silu(self.bn1(self.conv1(x)))
        h = self.drop(h)
        h = self.bn2(self.conv2(h))
        if self.harm_conv is not None:
            h = h + 0.5 * self.harm_conv(h)
        h = self.se(h)
        return F.silu(h + self.shortcut(x))


class KeyNet(nn.Module):
    """Custom Pitch-Equivariant Musical Key Classifier."""

    def __init__(self, in_channels: int = 2, base_ch: int = 32, dropout: float = 0.2):
        super().__init__()
        # Stem: preserves 120 frequency bins (5 octaves x 24 bins/oct)
        self.stem = nn.Sequential(
            nn.Conv2d(in_channels, base_ch, kernel_size=(5, 5), padding=(2, 2), bias=False),
            nn.BatchNorm2d(base_ch),
            nn.SiLU(),
        )

        # Stage 1: 120 freq bins, harmonic dilation = 14 bins (perfect fifth = 7 semitones)
        self.stage1 = HarmonicResBlock(base_ch, base_ch * 2, dropout=dropout * 0.5, harmonic_dilation=14)
        self.pool1 = nn.MaxPool2d(kernel_size=(1, 2))  # time / 2, freq = 120

        # Stage 2: 120 -> 60 freq bins (exact 5 octaves x 12 semitones!)
        # Harmonic dilation = 24 bins (exact 1 octave!)
        self.stage2 = HarmonicResBlock(base_ch * 2, base_ch * 3, dropout=dropout * 0.75, harmonic_dilation=24)
        self.pool2 = nn.AvgPool2d(kernel_size=(2, 2))  # freq: 120 -> 60 (1 bin = 1 semitone), time / 4

        # Stage 3: 60 freq bins, harmonic dilation = 7 (fifth) & 12 (octave)
        self.stage3 = HarmonicResBlock(base_ch * 3, base_ch * 4, dropout=dropout, harmonic_dilation=12)
        self.pool3 = nn.MaxPool2d(kernel_size=(1, 2))  # time / 8, freq = 60

        c_feat = base_ch * 4  # 128

        # Octave-aware aggregation: combines the 5 octaves (0=sub-bass .. 4=high) while preserving pitch class (12)
        # Learns distinct weights for bass octaves vs harmonic mid octaves
        self.octave_proj = nn.Sequential(
            nn.Conv2d(c_feat * 5, c_feat, kernel_size=1, bias=False),
            nn.BatchNorm2d(c_feat),
            nn.SiLU(),
            nn.Dropout(dropout),
        )

        # Temporal Attention Pooling: focuses on tonal chorus/bass sections, ignores drum breaks/silence
        self.time_attn = nn.Sequential(
            nn.Conv1d(c_feat, c_feat // 2, kernel_size=3, padding=1),
            nn.Tanh(),
            nn.Conv1d(c_feat // 2, 1, kernel_size=1),
        )

        # Pitch-Equivariant Circular 1D Conv head over the 12 pitch classes!
        # Any pitch shift by +k semitones shifts the output by +k (mod 12) identically!
        self.chroma_head = nn.Sequential(
            nn.Conv1d(c_feat, c_feat, kernel_size=12, padding=0, bias=False),  # handled with circular pad below
        )
        # Replace with explicit multi-scale circular convs for rich chord/scale interval modeling
        self.circ1 = nn.Conv1d(c_feat, c_feat, kernel_size=5, padding=2, padding_mode="circular", bias=False)
        self.circ_bn1 = nn.BatchNorm1d(c_feat)
        self.circ2 = nn.Conv1d(c_feat, c_feat, kernel_size=7, padding=3, padding_mode="circular", bias=False)
        self.circ_bn2 = nn.BatchNorm1d(c_feat)
        self.circ_drop = nn.Dropout(dropout)
        # Global 12-semitone circular template matcher (kernel=12 with circular wrap) -> 2 modes (Major, Minor)
        self.classifier = nn.Conv1d(c_feat, 2, kernel_size=12, padding=0)
        # Clean up unused placeholder
        del self.chroma_head

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        # x: (B, 2, 120, T)
        h = self.stem(x)
        h = self.pool1(self.stage1(h))
        h = self.pool2(self.stage2(h))
        h = self.pool3(self.stage3(h))  # (B, C, 60, T')

        B, C, F_bins, T_prime = h.shape
        # Reshape 60 semitones into (5 octaves, 12 pitch classes)
        h = h.view(B, C, 5, 12, T_prime)
        # Stack octaves into channel dim: (B, C*5, 12, T') so bass vs mid octaves stay distinct
        h = h.reshape(B, C * 5, 12, T_prime)
        h = self.octave_proj(h)  # (B, C, 12, T')

        # Temporal Attention Pooling
        # Pool pitch-class axis for attention weights -> (B, C, T')
        t_feat = h.mean(dim=2)
        attn_logits = self.time_attn(t_feat)  # (B, 1, T')
        attn_w = torch.softmax(attn_logits, dim=-1).unsqueeze(2)  # (B, 1, 1, T')
        # Weighted temporal average + mean residual for stability
        chroma_feat = 0.7 * (h * attn_w).sum(dim=-1) + 0.3 * h.mean(dim=-1)  # (B, C, 12)

        # Pitch-equivariant circular convolutions across the 12 pitch classes
        z = F.silu(self.circ_bn1(self.circ1(chroma_feat)))
        z = self.circ_drop(z)
        z = F.silu(self.circ_bn2(self.circ2(z))) + chroma_feat  # (B, C, 12)

        # Circular pad by 11 on the right so kernel_size=12 produces exact 12 circularly-shifted outputs
        z_pad = torch.cat([z, z[:, :, :11]], dim=-1)  # (B, C, 23)
        logits_2x12 = self.classifier(z_pad)  # (B, 2, 12): channel 0 = Major, channel 1 = Minor
        # Flatten to (B, 24): [0..11 Major, 12..23 Minor]
        return logits_2x12.reshape(B, 24)
