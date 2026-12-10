"""Audio loading and feature extraction (Log-CQT for Key, Multi-Band Flux for BPM)."""
from __future__ import annotations

import subprocess
from pathlib import Path
from typing import Tuple

import librosa
import numpy as np
from scipy.ndimage import median_filter

SR = 22050
# KeyNet CQT configuration: 24 bins/octave (2 bins per semitone) x 5 octaves = 120 bins
# Starting at C1 (32.703 Hz) up to B5 (~987.77 Hz) — covers sub-bass roots through melodic range
KEY_BINS_PER_OCTAVE = 24
KEY_N_BINS = 120  # 5 octaves = 60 semitones * 2 bins/semitone
KEY_FMIN = float(librosa.note_to_hz("C1"))
KEY_HOP = 4410  # 5.0 frames per second at SR=22050 (fast, clean, captures chord changes)

# TempoNet Multi-Band Onset configuration: 50 Hz frame rate (hop = 441 at SR=22050)
TEMPO_HOP = 441  # 50.0 fps
TEMPO_FPS = SR / TEMPO_HOP  # 50.0
TEMPO_N_FFT = 1024


def load_audio(path: str | Path, sr: int = SR, max_duration: float = 180.0) -> np.ndarray:
    """Load mono float32 audio via ffmpeg (supports mp3, wav, flac, m4a, ogg, au, opus)."""
    path = Path(path)
    cmd = [
        "ffmpeg", "-v", "error",
        "-i", str(path),
        "-t", str(max_duration),
        "-ac", "1",
        "-ar", str(sr),
        "-f", "f32le",
        "-",
    ]
    res = subprocess.run(
        cmd,
        capture_output=True,
        check=True,
        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
    )
    y = np.frombuffer(res.stdout, dtype=np.float32).copy()
    if len(y) < sr * 3 or np.max(np.abs(y)) < 1e-5:
        raise ValueError(f"Audio too short or silent: {path}")
    # Peak normalize
    y /= (np.max(np.abs(y)) + 1e-8)
    return y


def extract_key_cqt(y: np.ndarray, sr: int = SR) -> np.ndarray:
    """Extract 2-channel Log-CQT spectrogram for KeyNet:
    Channel 0: Full signal log-CQT (120, T)
    Channel 1: Harmonic-enhanced log-CQT (median-filtered along time axis to suppress drums) (120, T)
    Returns float32 array of shape (2, 120, T).
    """
    cqt = np.abs(
        librosa.cqt(
            y,
            sr=sr,
            hop_length=KEY_HOP,
            fmin=KEY_FMIN,
            n_bins=KEY_N_BINS,
            bins_per_octave=KEY_BINS_PER_OCTAVE,
        )
    ).astype(np.float32)

    # Log compression
    log_cqt = np.log1p(10.0 * cqt)

    # Fast harmonic enhancement via horizontal median filter (suppresses short percussive transients)
    harm_cqt = median_filter(log_cqt, size=(1, 7))

    # Per-track standardization (zero mean, unit variance) for channel robustness
    for ch in (log_cqt, harm_cqt):
        mu = ch.mean()
        sd = ch.std() + 1e-6
        ch -= mu
        ch /= sd

    return np.stack([log_cqt, harm_cqt], axis=0).astype(np.float32)


def extract_multiband_onset(y: np.ndarray, sr: int = SR) -> np.ndarray:
    """Extract 4-band log-compressed spectral flux onset envelopes at 50 fps.
    Bands:
      0: Sub-bass / Kick     (30 - 130 Hz)
      1: Low-Mid / Snare     (130 - 500 Hz)
      2: Mid / Vocals+Synth  (500 - 2500 Hz)
      3: High / Hi-hats      (2500 - 8000 Hz)
    Returns float32 array of shape (4, T).
    """
    S = np.abs(librosa.stft(y, n_fft=TEMPO_N_FFT, hop_length=TEMPO_HOP)).astype(np.float32)
    log_S = np.log1p(20.0 * S)
    freqs = librosa.fft_frequencies(sr=sr, n_fft=TEMPO_N_FFT)

    bands = [
        (freqs >= 30) & (freqs < 130),
        (freqs >= 130) & (freqs < 500),
        (freqs >= 500) & (freqs < 2500),
        (freqs >= 2500) & (freqs <= 8000),
    ]

    # Positive first-order difference (half-wave rectified spectral flux)
    diff = np.maximum(np.diff(log_S, axis=1, prepend=log_S[:, :1]), 0.0)

    envelopes = []
    # Adaptive local mean subtraction window (~0.5 sec = 25 frames)
    win = 25
    kernel = np.ones(win, dtype=np.float32) / win

    for mask in bands:
        env = diff[mask].mean(axis=0)
        # Subtract local moving average to sharpen beat attacks
        local_bg = np.convolve(env, kernel, mode="same")
        env = np.maximum(env - local_bg, 0.0)
        # Normalize per band
        sd = env.std() + 1e-6
        env = env / sd
        envelopes.append(env)

    return np.stack(envelopes, axis=0).astype(np.float32)
