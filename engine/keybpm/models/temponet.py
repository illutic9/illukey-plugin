"""TempoNet: Multi-Scale Dilated TCN + Differentiable Neural Autocorrelation Tempogram + Octave-Aware 1D ResNet.

Input:  (B, 4, T)   — 4-band onset envelopes at 50 fps (Kick/Sub, Snare/Low-Mid, Mid, Hi-Hat)
Output: (B, 181)    — Logits over integer BPMs from 40 to 220
"""
from __future__ import annotations

import torch
import torch.nn as nn
import torch.nn.functional as F

BPM_MIN = 40
BPM_MAX = 220
NUM_BPM_CLASSES = BPM_MAX - BPM_MIN + 1  # 181
TEMPO_FPS = 50.0


class DilatedTCNBlock(nn.Module):
    def __init__(self, in_ch: int, out_ch: int, dilation: int, dropout: float = 0.15):
        super().__init__()
        self.conv1 = nn.Conv1d(in_ch, out_ch, kernel_size=5, padding=2 * dilation, dilation=dilation, bias=False)
        self.bn1 = nn.BatchNorm1d(out_ch)
        self.conv2 = nn.Conv1d(out_ch, out_ch, kernel_size=5, padding=2 * dilation, dilation=dilation, bias=False)
        self.bn2 = nn.BatchNorm1d(out_ch)
        self.drop = nn.Dropout(dropout)
        self.skip = nn.Conv1d(in_ch, out_ch, kernel_size=1, bias=False) if in_ch != out_ch else nn.Identity()

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        h = F.silu(self.bn1(self.conv1(x)))
        h = self.drop(h)
        h = self.bn2(self.conv2(h))
        return F.silu(h + self.skip(x))


class DifferentiableTempogram(nn.Module):
    """Computes exact differentiable FFT autocorrelation sampled at 1x, 2x, 3x beat periods for BPM 40..220."""

    def __init__(self, fps: float = TEMPO_FPS, bpm_min: int = BPM_MIN, bpm_max: int = BPM_MAX):
        super().__init__()
        bpms = torch.arange(bpm_min, bpm_max + 1, dtype=torch.float32)  # (181,)
        # Lags in frames for 1x, 2x, 3x beat intervals
        lags_1 = (60.0 * fps * 1.0) / bpms
        lags_2 = (60.0 * fps * 2.0) / bpms
        lags_3 = (60.0 * fps * 3.0) / bpms
        self.register_buffer("lags", torch.stack([lags_1, lags_2, lags_3], dim=0))  # (3, 181)

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        """x: (B, C, T) -> returns (B, C * 3, 181)."""
        B, C, T = x.shape
        x_centered = x - x.mean(dim=-1, keepdim=True)
        # Zero-pad to power of 2 >= 2*T for linear autocorrelation via FFT
        n_fft = 1
        while n_fft < 2 * T:
            n_fft <<= 1

        # Compute FFT in float32 (MPS supports rfft cleanly in float32)
        F_x = torch.fft.rfft(x_centered, n=n_fft, dim=-1)
        ac = torch.fft.irfft(F_x * torch.conj(F_x), n=n_fft, dim=-1)[..., :T]
        # Normalize by lag-0 energy
        denom = ac[..., :1].clamp(min=1e-6)
        ac = ac / denom  # (B, C, T)

        # Sample ac at fractional lags via linear interpolation
        outs = []
        for m in range(3):
            lag = self.lags[m]  # (181,)
            valid = (lag < (T - 2)).float()
            lag_clamped = lag.clamp(0, T - 2)
            idx0 = lag_clamped.floor().long()
            idx1 = (idx0 + 1).clamp(max=T - 1)
            frac = (lag_clamped - idx0.float()).view(1, 1, -1)

            v0 = ac[:, :, idx0]
            v1 = ac[:, :, idx1]
            sampled = ((1.0 - frac) * v0 + frac * v1) * valid.view(1, 1, -1)
            outs.append(sampled)

        return torch.cat(outs, dim=1)  # (B, C * 3, 181)


class TempoNet(nn.Module):
    """Custom Multi-Scale TCN + Neural Autocorrelation + Octave-Aware Tempo Classifier."""

    def __init__(self, in_bands: int = 4, tcn_ch: int = 24, dropout: float = 0.2):
        super().__init__()
        self.stem = nn.Sequential(
            nn.Conv1d(in_bands, tcn_ch, kernel_size=7, padding=3, bias=False),
            nn.BatchNorm1d(tcn_ch),
            nn.SiLU(),
        )
        # Multi-scale dilated TCN extracts beat/downbeat/subdivision activations from Kick/Snare/Mid/Hat
        self.tcn = nn.Sequential(
            DilatedTCNBlock(tcn_ch, tcn_ch, dilation=1, dropout=dropout * 0.5),
            DilatedTCNBlock(tcn_ch, tcn_ch, dilation=2, dropout=dropout * 0.5),
            DilatedTCNBlock(tcn_ch, tcn_ch, dilation=4, dropout=dropout * 0.75),
            DilatedTCNBlock(tcn_ch, tcn_ch, dilation=8, dropout=dropout * 0.75),
            DilatedTCNBlock(tcn_ch, tcn_ch, dilation=16, dropout=dropout),
        )

        self.tempogram = DifferentiableTempogram()

        # Input to BPM-axis head: (tcn_ch + in_bands) * 3 channels over 181 BPM bins
        bpm_in_ch = (tcn_ch + in_bands) * 3  # (24 + 4) * 3 = 84

        # BPM-axis feature extractor
        self.bpm_conv = nn.Sequential(
            nn.Conv1d(bpm_in_ch, 64, kernel_size=5, padding=2, bias=False),
            nn.BatchNorm1d(64),
            nn.SiLU(),
            nn.Dropout(dropout),
            nn.Conv1d(64, 64, kernel_size=7, padding=3, bias=False),
            nn.BatchNorm1d(64),
            nn.SiLU(),
        )

        # Global Self-Attention across the 181 BPM bins!
        # Directly lets bin B attend to bin 2*B and 0.5*B to resolve half-time / double-time ambiguity!
        self.bpm_pos = nn.Parameter(torch.randn(1, 64, NUM_BPM_CLASSES) * 0.02)
        self.attn = nn.MultiheadAttention(embed_dim=64, num_heads=4, dropout=dropout, batch_first=True)
        self.norm1 = nn.LayerNorm(64)
        self.ffn = nn.Sequential(
            nn.Linear(64, 128),
            nn.SiLU(),
            nn.Dropout(dropout),
            nn.Linear(128, 64),
        )
        self.norm2 = nn.LayerNorm(64)

        self.head = nn.Sequential(
            nn.Conv1d(64, 32, kernel_size=3, padding=1),
            nn.SiLU(),
            nn.Conv1d(32, 1, kernel_size=1),
        )

    def forward(self, x: torch.Tensor) -> torch.Tensor:
        # x: (B, 4, T)
        act = self.tcn(self.stem(x))  # (B, 24, T)
        # Concatenate raw 4-band onset skip connection with learned activations
        combined = torch.cat([x, act], dim=1)  # (B, 28, T)

        # Differentiable multi-lag autocorrelation tempogram -> (B, 84, 181)
        tg = self.tempogram(combined)
        h = self.bpm_conv(tg) + self.bpm_pos  # (B, 64, 181)

        # Global self-attention across all 181 BPM candidates for octave disambiguation
        h_seq = h.transpose(1, 2)  # (B, 181, 64)
        attn_out, _ = self.attn(h_seq, h_seq, h_seq)
        h_seq = self.norm1(h_seq + attn_out)
        h_seq = self.norm2(h_seq + self.ffn(h_seq))
        h = h_seq.transpose(1, 2)  # (B, 64, 181)

        logits = self.head(h).squeeze(1)  # (B, 181)
        return logits
