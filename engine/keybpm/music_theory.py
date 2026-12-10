"""Music theory utilities: 24-key mapping, Camelot wheel, MIREX key scoring, BPM octave metrics."""
from __future__ import annotations

import re
from typing import Optional, Tuple

# Canonical 24-class ordering:
# 0..11: Major (C, C#, D, D#, E, F, F#, G, G#, A, A#, B)
# 12..23: Minor (Cm, C#m, Dm, D#m, Em, Fm, F#m, Gm, G#m, Am, A#m, Bm)
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
KEY_NAMES = [f"{n}" for n in NOTE_NAMES] + [f"{n}m" for n in NOTE_NAMES]

# Camelot Wheel notation (DJ standard)
CAMELOT_MAP = {
    "C": "8B", "C#": "3B", "D": "10B", "D#": "5B", "E": "12B", "F": "7B",
    "F#": "2B", "G": "9B", "G#": "4B", "A": "11B", "A#": "6B", "B": "1B",
    "Cm": "5A", "C#m": "12A", "Dm": "7A", "D#m": "2A", "Em": "9A", "Fm": "4A",
    "F#m": "11A", "Gm": "6A", "G#m": "1A", "Am": "8A", "A#m": "3A", "Bm": "10A",
}

ENHARMONIC_TO_PC = {
    "C": 0, "B#": 0,
    "C#": 1, "DB": 1,
    "D": 2,
    "D#": 3, "EB": 3,
    "E": 4, "FB": 4,
    "F": 5, "E#": 5,
    "F#": 6, "GB": 6,
    "G": 7,
    "G#": 8, "AB": 8,
    "A": 9,
    "A#": 10, "BB": 10,
    "B": 11, "CB": 11,
}


def parse_key_label(label: str) -> Optional[int]:
    """Parse any standard key string (e.g. 'C major', 'F#m', 'Bb min', 'Ab:maj', 'G# minor') -> 0..23."""
    if not label:
        return None
    s = label.strip()
    if not s or s.lower() in {"none", "unknown", "n/a", "-", "no key"}:
        return None

    # Handle formats like "C:maj", "F#:min", "Bb minor", "A#m", "Eb", "C major"
    s_clean = s.replace(":", " ").replace("_", " ").strip()
    m = re.match(r"^([A-Ga-g])([#b]?)\s*(.*)$", s_clean)
    if not m:
        return None

    note = (m.group(1).upper() + m.group(2).upper())
    if note not in ENHARMONIC_TO_PC:
        return None
    pc = ENHARMONIC_TO_PC[note]

    mode_str = m.group(3).strip().lower()
    if mode_str in {"", "maj", "major", "m_maj", "ionian"}:
        is_minor = False
    elif mode_str in {"m", "min", "minor", "aeolian"} or mode_str.startswith("min"):
        is_minor = True
    elif mode_str.startswith("maj"):
        is_minor = False
    else:
        # Unknown mode (e.g., dorian, mixolydian) — skip for strict major/minor training
        return None

    return pc + (12 if is_minor else 0)


def key_id_to_name(key_id: int) -> str:
    return KEY_NAMES[key_id % 24]


def key_id_to_camelot(key_id: int) -> str:
    return CAMELOT_MAP[KEY_NAMES[key_id % 24]]


def transpose_key_id(key_id: int, semitones: int) -> int:
    """Transpose a 0..23 key index by `semitones`, preserving major/minor mode."""
    is_minor = key_id >= 12
    pc = (key_id % 12 + semitones) % 12
    return pc + (12 if is_minor else 0)


def mirex_key_score(pred_id: int, true_id: int) -> float:
    """Official MIREX Key Estimation weighted score:
    - 1.0: Exact match
    - 0.5: Perfect fifth (dominant / subdominant, same mode)
    - 0.3: Relative major/minor (e.g. C major <-> A minor)
    - 0.2: Parallel major/minor (e.g. C major <-> C minor)
    - 0.0: Other
    """
    if pred_id == true_id:
        return 1.0

    pred_pc, pred_min = pred_id % 12, pred_id >= 12
    true_pc, true_min = true_id % 12, true_id >= 12

    # Same mode, fifth apart (+7 or -7 = +5)
    if pred_min == true_min and ((pred_pc - true_pc) % 12 in (5, 7)):
        return 0.5

    # Relative major/minor: Major root - 3 semitones == Minor root
    if pred_min != true_min:
        if not true_min and pred_pc == (true_pc - 3) % 12:
            return 0.3
        if true_min and pred_pc == (true_pc + 3) % 12:
            return 0.3
        # Parallel major/minor
        if pred_pc == true_pc:
            return 0.2

    return 0.0


def bpm_accuracy(pred_bpm: float, true_bpm: float, tol: float = 0.04) -> Tuple[bool, bool]:
    """MIREX standard Tempo evaluation:
    - acc1: within ±4% of true_bpm
    - acc2: within ±4% of true_bpm * {1, 2, 0.5, 3, 1/3}
    """
    if true_bpm <= 0 or pred_bpm <= 0:
        return False, False
    acc1 = abs(pred_bpm - true_bpm) <= tol * true_bpm
    if acc1:
        return True, True
    for factor in (2.0, 0.5, 3.0, 1.0 / 3.0):
        if abs(pred_bpm - true_bpm * factor) <= tol * (true_bpm * factor):
            return False, True
    return False, False
