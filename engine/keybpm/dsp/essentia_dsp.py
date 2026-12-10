"""Optional Essentia HPCP + RhythmExtractor2013 probability provider (graceful fallback if unavailable)."""
from __future__ import annotations

from typing import Optional, Tuple

import numpy as np

from keybpm.dsp.bpm_dsp import BPM_GRID, BPM_MAX, BPM_MIN
from keybpm.music_theory import parse_key_label

try:
    import essentia
    import essentia.standard as es
    essentia.log.infoActive = False
    essentia.log.warningActive = False
    HAS_ESSENTIA = True
except Exception:
    HAS_ESSENTIA = False


def _key_soft_dist(key_id: int, strength: float) -> np.ndarray:
    """Convert an Essentia key prediction + strength into a calibrated 24-class probability vector."""
    probs = np.full(24, 0.01, dtype=np.float32)
    s = float(np.clip(strength, 0.25, 0.98))
    probs[key_id] += s * 3.0
    # Mild credit to relative major/minor & fifth for smooth fusion
    pc, is_min = key_id % 12, key_id >= 12
    rel = ((pc + 3) % 12) if is_min else ((pc - 3) % 12 + 12)
    fifth = ((pc + 7) % 12) + (12 if is_min else 0)
    probs[rel] += s * 0.25
    probs[fifth] += s * 0.15
    probs /= probs.sum()
    return probs


def extract_essentia_key_probs(y_44k: np.ndarray) -> Optional[np.ndarray]:
    """Combine Essentia's 3 best HPCP key profiles (edma, bgate, temperley) into a 24-class distribution."""
    if not HAS_ESSENTIA:
        return None
    y = np.ascontiguousarray(y_44k, dtype=np.float32)
    acc = np.zeros(24, dtype=np.float32)
    for prof, w in (("edma", 0.40), ("bgate", 0.35), ("temperley", 0.25)):
        k, sc, st = es.KeyExtractor(profileType=prof)(y)
        kid = parse_key_label(f"{k} {sc}")
        if kid is not None:
            acc += w * _key_soft_dist(kid, float(st))
    s = acc.sum()
    return (acc / s).astype(np.float32) if s > 1e-9 else None


def extract_essentia_bpm_probs(y_44k: np.ndarray) -> Optional[Tuple[float, np.ndarray]]:
    """Run Essentia RhythmExtractor2013 and convert BPM + confidence to a 181-bin Gaussian distribution."""
    if not HAS_ESSENTIA:
        return None
    y = np.ascontiguousarray(y_44k, dtype=np.float32)
    bpm, _ticks, conf, _estimates, _intervals = es.RhythmExtractor2013(method="multifeature")(y)
    bpm = float(bpm)
    if not (BPM_MIN <= bpm <= BPM_MAX):
        return None
    sigma = 1.6 if conf > 1.5 else 2.5
    p = np.exp(-0.5 * ((BPM_GRID - bpm) / sigma) ** 2).astype(np.float32)
    # Also add tiny octave mass so neural models can disambiguate cleanly
    for mult, w in ((2.0, 0.12), (0.5, 0.12)):
        bm = bpm * mult
        if BPM_MIN <= bm <= BPM_MAX:
            p += w * np.exp(-0.5 * ((BPM_GRID - bm) / (sigma * 1.2)) ** 2).astype(np.float32)
    p /= (p.sum() + 1e-12)
    return bpm, p
