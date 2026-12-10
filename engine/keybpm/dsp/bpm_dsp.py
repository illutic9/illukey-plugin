"""Advanced DSP BPM Detector:
- 4-band log-compressed spectral flux (Kick/Sub, Snare/Low-Mid, Mid, Hi-Hat) at 50 fps
- Hybrid Autocorrelation + Comb-Filter Bank Tempogram (40..220 BPM)
- Harmonic-series joint scoring + perceptual multi-genre prior for octave (2x/0.5x) disambiguation
- Parabolic sub-BPM refinement
"""
from __future__ import annotations

from dataclasses import dataclass
from typing import List, Tuple

import numpy as np

from keybpm.audio import SR, TEMPO_FPS, extract_multiband_onset

BPM_MIN = 40
BPM_MAX = 220
BPM_GRID = np.arange(BPM_MIN, BPM_MAX + 1, dtype=np.float64)  # 181 integer BPM classes


@dataclass
class DSPBpmResult:
    bpm: float
    bpm_int: int
    confidence: float
    half_bpm: float
    double_bpm: float
    probs: np.ndarray  # shape (181,) aligned with BPM_MIN..BPM_MAX
    top3: List[Tuple[float, float]]


def _autocorr_tempogram(env: np.ndarray, fps: float, bpms: np.ndarray) -> np.ndarray:
    """Compute normalized autocorrelation evaluated at lags corresponding to `bpms`."""
    n = len(env)
    x = env - env.mean()
    # Fast FFT autocorrelation
    n_fft = 1 << int(np.ceil(np.log2(2 * n)))
    F = np.fft.rfft(x, n=n_fft)
    ac = np.fft.irfft(F * np.conj(F), n=n_fft)[:n]
    if ac[0] <= 1e-12:
        return np.zeros_like(bpms)
    ac = ac / ac[0]

    # Sample autocorrelation at fractional lags corresponding to 1x, 2x, 3x beat periods
    scores = np.zeros(len(bpms), dtype=np.float64)
    for mult, w in ((1.0, 0.55), (2.0, 0.30), (3.0, 0.15)):
        lags = (60.0 * fps * mult) / bpms
        valid = (lags >= 2) & (lags < n - 2)
        idx = np.floor(lags[valid]).astype(int)
        frac = lags[valid] - idx
        vals = (1.0 - frac) * ac[idx] + frac * ac[idx + 1]
        scores[valid] += w * np.maximum(vals, 0.0)
    return scores


def _comb_tempogram(env: np.ndarray, fps: float, bpms: np.ndarray) -> np.ndarray:
    """Evaluate Fourier/comb periodicity magnitude at each BPM and its 2nd harmonic."""
    t = np.arange(len(env), dtype=np.float64) / fps
    # Center signal
    x = env - env.mean()
    norm = np.linalg.norm(x) + 1e-12
    x = x / norm

    # Vectorized DFT at target BPM frequencies (Hz = bpm / 60)
    freqs = bpms / 60.0
    # Fundamental (1x) and 2nd harmonic (2x, captures eighth-note subdivisions)
    phase1 = -2.0 * np.pi * np.outer(freqs, t)
    mag1 = np.abs(np.exp(1j * phase1) @ x)
    mag2 = np.abs(np.exp(2j * phase1) @ x)
    return 0.70 * mag1 + 0.30 * mag2


def _perceptual_prior(bpms: np.ndarray) -> np.ndarray:
    """Multi-genre perceptual tempo prior (log-normal centered around ~118 BPM).
    Broadly supports 75..165 BPM (Ballad, Hip-Hop, Pop, V-Pop, EDM, DnB) while
    gently penalizing extreme <65 or >175 BPM octave hallucinations.
    """
    # Log-BPM Gaussian centered at log2(118) with sigma = 0.42 octaves
    log_b = np.log2(bpms)
    center = np.log2(118.0)
    sigma = 0.42
    prior = np.exp(-0.5 * ((log_b - center) / sigma) ** 2)
    return 0.35 + 0.65 * prior


def detect_bpm_dsp(y: np.ndarray, sr: int = SR, onset: np.ndarray | None = None) -> DSPBpmResult:
    """Detect BPM from audio or precomputed 4-band onset envelopes."""
    if onset is None:
        onset = extract_multiband_onset(y, sr=sr)

    # Cap length to 90s (~4500 frames) for fast comb computation while keeping full stability
    max_frames = int(90 * TEMPO_FPS)
    if onset.shape[1] > max_frames:
        # Take middle 90s (avoids long ambient intros/outros)
        start = (onset.shape[1] - max_frames) // 2
        onset_seg = onset[:, start : start + max_frames]
    else:
        onset_seg = onset

    # Band weights: Kick/Sub and Snare are strongest rhythmic anchors across genres
    band_weights = np.array([1.35, 1.20, 0.80, 0.65], dtype=np.float64)
    band_weights /= band_weights.sum()

    ac_total = np.zeros_like(BPM_GRID)
    comb_total = np.zeros_like(BPM_GRID)

    for b_idx in range(onset_seg.shape[0]):
        env = onset_seg[b_idx].astype(np.float64)
        ac_s = _autocorr_tempogram(env, TEMPO_FPS, BPM_GRID)
        comb_s = _comb_tempogram(env, TEMPO_FPS, BPM_GRID)
        # Normalize each band's curve to [0, 1]
        ac_s = ac_s / (ac_s.max() + 1e-12)
        comb_s = comb_s / (comb_s.max() + 1e-12)
        ac_total += band_weights[b_idx] * ac_s
        comb_total += band_weights[b_idx] * comb_s

    # Raw fused tempogram (sharp peaks from product + stability from sum)
    raw_score = 0.45 * ac_total + 0.35 * comb_total + 0.20 * (ac_total * comb_total)

    # Harmonic-series reinforcement (a true tempo T also has energy at 0.5T and 2T)
    enhanced = raw_score.copy()
    for i, b in enumerate(BPM_GRID):
        # Check 2x and 0.5x support
        b2 = int(round(b * 2))
        bh = int(round(b * 0.5))
        if BPM_MIN <= b2 <= BPM_MAX:
            enhanced[i] += 0.18 * raw_score[b2 - BPM_MIN]
        if BPM_MIN <= bh <= BPM_MAX:
            enhanced[i] += 0.12 * raw_score[bh - BPM_MIN]

    # Apply smooth multi-genre perceptual prior to resolve octave ambiguity
    final_score = enhanced * _perceptual_prior(BPM_GRID)

    # Convert to probability distribution over 40..220 BPM
    z = (final_score - final_score.max()) / 0.08
    probs = np.exp(z)
    probs /= (probs.sum() + 1e-12)

    best_idx = int(np.argmax(final_score))
    best_bpm = float(BPM_GRID[best_idx])

    # Parabolic sub-BPM interpolation for fractional precision
    if 0 < best_idx < len(BPM_GRID) - 1:
        y0, y1, y2 = final_score[best_idx - 1], final_score[best_idx], final_score[best_idx + 1]
        denom = (y0 - 2 * y1 + y2)
        if abs(denom) > 1e-12:
            delta = 0.5 * (y0 - y2) / denom
            if -0.5 <= delta <= 0.5:
                best_bpm = float(BPM_GRID[best_idx] + delta)

    # Confidence: probability mass within ±2 BPM of peak
    lo = max(0, best_idx - 2)
    hi = min(len(probs), best_idx + 3)
    confidence = float(probs[lo:hi].sum())

    # Top-3 distinct peaks (separated by at least 4 BPM)
    sorted_idx = np.argsort(final_score)[::-1]
    top3: List[Tuple[float, float]] = []
    for idx in sorted_idx:
        cand = float(BPM_GRID[idx])
        if all(abs(cand - prev[0]) >= 4.0 for prev in top3):
            p_lo, p_hi = max(0, idx - 2), min(len(probs), idx + 3)
            top3.append((cand, float(probs[p_lo:p_hi].sum())))
        if len(top3) == 3:
            break

    return DSPBpmResult(
        bpm=round(best_bpm, 1),
        bpm_int=int(round(best_bpm)),
        confidence=confidence,
        half_bpm=round(best_bpm / 2.0, 1),
        double_bpm=round(best_bpm * 2.0, 1),
        probs=probs.astype(np.float32),
        top3=top3,
    )
