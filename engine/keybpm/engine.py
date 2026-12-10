"""KeyBPM-Lab v2 Meta-Ensemble Engine:
- Key : KeyNet (Harmonic ResNet-SE) + KeyCRNN (BiGRU chord-progression) + Essentia HPCP + DSP v2
- BPM : TempoNet (TCN+Attn) + TempoNetV2 (Inception-TCN+Transformer, Time-Stretch TTA) + Essentia Rhythm2013 + DSP v2
- Supports genre-aware BPM range preference (auto, trap, hiphop, edm, ballad)
"""
from __future__ import annotations

import json
from dataclasses import asdict, dataclass
from pathlib import Path
from typing import Dict, List, Optional, Tuple

import numpy as np
import torch
import torch.nn.functional as F

from keybpm.audio import SR, extract_key_cqt, extract_multiband_onset, load_audio
from keybpm.dsp.bpm_dsp import BPM_GRID, BPM_MAX, BPM_MIN, detect_bpm_dsp
from keybpm.dsp.essentia_dsp import HAS_ESSENTIA, extract_essentia_bpm_probs, extract_essentia_key_probs
from keybpm.dsp.key_dsp import detect_key_dsp
from keybpm.models.keycrnn import KeyCRNN
from keybpm.models.keynet import KeyNet
from keybpm.models.temponet import NUM_BPM_CLASSES, TempoNet
from keybpm.models.temponet_v2 import TempoNetV2
from keybpm.music_theory import key_id_to_camelot, key_id_to_name

DEFAULT_CKPT_DIR = Path(__file__).resolve().parent.parent / "checkpoints"

BPM_RANGE_PRESETS: Dict[str, Optional[Tuple[float, float]]] = {
    "auto": None,
    "trap": (110.0, 185.0),
    "drill": (125.0, 165.0),
    "edm": (100.0, 160.0),
    "hiphop": (65.0, 115.0),
    "ballad": (55.0, 105.0),
}


@dataclass
class AnalysisResult:
    file: str
    key: str
    camelot: str
    key_confidence: float
    key_top3: List[Tuple[str, float]]
    bpm: float
    bpm_int: int
    bpm_confidence: float
    bpm_half: float
    bpm_double: float
    bpm_top3: List[Tuple[float, float]]
    tuning_cents: float
    mode: str

    def to_dict(self) -> Dict:
        return asdict(self)


def _shift_cqt_semitones(cqt: np.ndarray, semitones: int) -> np.ndarray:
    if semitones == 0:
        return cqt
    bins = semitones * 2
    out = np.zeros_like(cqt)
    if bins > 0:
        out[:, bins:, :] = cqt[:, :-bins, :]
    else:
        out[:, :bins, :] = cqt[:, -bins:, :]
    return out


def _time_stretch_onset(onset: np.ndarray, rate: float) -> np.ndarray:
    if abs(rate - 1.0) < 1e-4:
        return onset
    _C, T = onset.shape
    new_T = max(32, int(round(T / rate)))
    old_idx = np.linspace(0, T - 1, new_T, dtype=np.float32)
    i0 = np.floor(old_idx).astype(int)
    i1 = np.minimum(i0 + 1, T - 1)
    frac = old_idx - i0
    return ((1.0 - frac)[None, :] * onset[:, i0] + frac[None, :] * onset[:, i1]).astype(np.float32)


def _probs_to_bpm(probs: np.ndarray) -> float:
    idx = int(np.argmax(probs))
    lo = max(0, idx - 2)
    hi = min(len(probs), idx + 3)
    w = probs[lo:hi]
    return float(np.sum(w * BPM_GRID[lo:hi]) / (np.sum(w) + 1e-12))


def _apply_bpm_range(bpm: float, probs: np.ndarray, bpm_range: str) -> float:
    bounds = BPM_RANGE_PRESETS.get(bpm_range)
    if bounds is None:
        return bpm
    lo_b, hi_b = bounds
    if lo_b <= bpm <= hi_b:
        return bpm
    if bpm < lo_b and lo_b <= bpm * 2.0 <= hi_b:
        return bpm * 2.0
    if bpm > hi_b and lo_b <= bpm / 2.0 <= hi_b:
        return bpm / 2.0
    return bpm


class HybridKeyBPMEngine:
    """Production local Key & BPM Meta-Ensemble (Apple M1 MPS / CPU)."""

    def __init__(
        self,
        checkpoint_dir: str | Path = DEFAULT_CKPT_DIR,
        device: Optional[str] = None,
        use_tta: bool = True,
        use_essentia: bool = True,
    ):
        self.checkpoint_dir = Path(checkpoint_dir)
        self.device = torch.device(device if device else ("mps" if torch.backends.mps.is_available() else "cpu"))
        self.use_tta = use_tta
        self.use_essentia = use_essentia and HAS_ESSENTIA

        self.key_model: Optional[KeyNet] = None
        self.key_crnn: Optional[KeyCRNN] = None
        self.tempo_model: Optional[TempoNet] = None
        self.tempo_v2: Optional[TempoNetV2] = None

        # Default calibrated ensemble weights (overridden by ensemble_config.json when present)
        self.key_weights = {"keynet": 0.40, "keycrnn": 0.35, "essentia": 0.18, "dsp": 0.07}
        self.tempo_weights = {"temponet": 0.35, "temponet_v2": 0.40, "essentia": 0.18, "dsp": 0.07}
        self.key_alpha = 0.75
        self.tempo_alpha = 0.85

        self._load_checkpoints()

    def _load_checkpoints(self) -> None:
        cfg_path = self.checkpoint_dir / "ensemble_config.json"
        if cfg_path.exists():
            cfg = json.loads(cfg_path.read_text())
            if "key_weights" in cfg:
                self.key_weights.update(cfg["key_weights"])
            if "tempo_weights" in cfg:
                self.tempo_weights.update(cfg["tempo_weights"])

        key_ckpt = self.checkpoint_dir / "keynet_best.pt"
        if key_ckpt.exists():
            ckpt = torch.load(key_ckpt, map_location=self.device, weights_only=False)
            base_ch = int(ckpt.get("base_ch", 24))
            m = KeyNet(in_channels=2, base_ch=base_ch, dropout=0.0).to(self.device)
            m.load_state_dict(ckpt["model_state"])
            m.eval()
            self.key_model = m
            self.key_alpha = float(ckpt.get("hybrid_alpha", 0.75))

        crnn_ckpt = self.checkpoint_dir / "keycrnn_best.pt"
        if crnn_ckpt.exists():
            ckpt = torch.load(crnn_ckpt, map_location=self.device, weights_only=False)
            m = KeyCRNN(in_channels=2, base_ch=24, gru_hidden=64, dropout=0.0).to(self.device)
            m.load_state_dict(ckpt["model_state"])
            m.eval()
            self.key_crnn = m

        tempo_ckpt = self.checkpoint_dir / "temponet_best.pt"
        if tempo_ckpt.exists():
            ckpt = torch.load(tempo_ckpt, map_location=self.device, weights_only=False)
            m = TempoNet(in_bands=4, tcn_ch=24, dropout=0.0).to(self.device)
            m.load_state_dict(ckpt["model_state"])
            m.eval()
            self.tempo_model = m
            self.tempo_alpha = float(ckpt.get("hybrid_alpha", 0.85))

        tempo_v2_ckpt = self.checkpoint_dir / "temponet_v2_best.pt"
        if tempo_v2_ckpt.exists():
            ckpt = torch.load(tempo_v2_ckpt, map_location=self.device, weights_only=False)
            m = TempoNetV2(in_bands=4, tcn_ch=32, d_model=80, dropout=0.0).to(self.device)
            m.load_state_dict(ckpt["model_state"])
            m.eval()
            self.tempo_v2 = m

    @torch.no_grad()
    def _predict_key_model(self, model: torch.nn.Module, cqt: np.ndarray, shifts: Tuple[int, ...]) -> np.ndarray:
        logits_acc = torch.zeros(24, device=self.device)
        for s in shifts:
            c_s = _shift_cqt_semitones(cqt, s)
            inp = torch.from_numpy(c_s).unsqueeze(0).to(self.device)
            logits = model(inp)[0]
            if s != 0:
                maj = torch.roll(logits[:12], shifts=-s, dims=0)
                min_ = torch.roll(logits[12:], shifts=-s, dims=0)
                logits = torch.cat([maj, min_], dim=0)
            logits_acc += logits / len(shifts)
        return F.softmax(logits_acc, dim=-1).cpu().numpy()

    def _predict_key_neural(self, cqt: np.ndarray) -> np.ndarray:
        shifts = (-2, -1, 0, 1, 2) if self.use_tta else (0,)
        parts, weights = [], []
        if self.key_model is not None:
            parts.append(self._predict_key_model(self.key_model, cqt, shifts))
            weights.append(self.key_weights["keynet"])
        if self.key_crnn is not None:
            parts.append(self._predict_key_model(self.key_crnn, cqt, shifts))
            weights.append(self.key_weights["keycrnn"])
        if not parts:
            return np.ones(24, dtype=np.float32) / 24.0
        w_sum = sum(weights) + 1e-12
        return sum((w / w_sum) * p for w, p in zip(weights, parts)).astype(np.float32)

    @torch.no_grad()
    def _predict_tempo_model(self, model: torch.nn.Module, onset: np.ndarray, rates: Tuple[float, ...]) -> np.ndarray:
        probs_acc = np.zeros(NUM_BPM_CLASSES, dtype=np.float64)
        for r in rates:
            x = _time_stretch_onset(onset, r)
            if x.shape[-1] > 4500:
                s = (x.shape[-1] - 4500) // 2
                x = x[:, s : s + 4500]
            logits = model(torch.from_numpy(x).unsqueeze(0).to(self.device))[0]
            p = F.softmax(logits, dim=-1).cpu().numpy()
            if abs(r - 1.0) < 1e-4:
                probs_acc += p
            else:
                mapped = np.interp(BPM_GRID * r, BPM_GRID, p, left=0.0, right=0.0)
                s_m = mapped.sum()
                if s_m > 1e-9:
                    mapped /= s_m
                probs_acc += mapped
        probs_acc /= len(rates)
        return probs_acc.astype(np.float32)

    def _predict_tempo_neural(self, onset: np.ndarray) -> np.ndarray:
        rates = (0.96, 1.0, 1.04) if self.use_tta else (1.0,)
        parts, weights = [], []
        if self.tempo_model is not None:
            parts.append(self._predict_tempo_model(self.tempo_model, onset, rates))
            weights.append(self.tempo_weights["temponet"])
        if self.tempo_v2 is not None:
            parts.append(self._predict_tempo_model(self.tempo_v2, onset, rates))
            weights.append(self.tempo_weights["temponet_v2"])
        if not parts:
            return np.ones(NUM_BPM_CLASSES, dtype=np.float32) / NUM_BPM_CLASSES
        w_sum = sum(weights) + 1e-12
        return sum((w / w_sum) * p for w, p in zip(weights, parts)).astype(np.float32)

    def analyze_audio(
        self,
        y: np.ndarray,
        sr: int = SR,
        file_label: str = "<buffer>",
        mode: str = "hybrid",
        bpm_range: str = "auto",
        y_44k: Optional[np.ndarray] = None,
    ) -> AnalysisResult:
        dsp_key = detect_key_dsp(y, sr=sr)
        onset = extract_multiband_onset(y, sr=sr)
        dsp_bpm = detect_bpm_dsp(y, sr=sr, onset=onset)

        ess_key_p = None
        ess_bpm_p = None
        if mode == "hybrid" and self.use_essentia:
            y_es = y_44k if y_44k is not None else y
            try:
                ess_key_p = extract_essentia_key_probs(y_es)
                res_b = extract_essentia_bpm_probs(y_es)
                ess_bpm_p = res_b[1] if res_b is not None else None
            except Exception:
                pass

        # ---- Key Ensemble ----
        if mode == "dsp":
            key_probs = dsp_key.probs
        else:
            cqt = extract_key_cqt(y, sr=sr)
            shifts = (-2, -1, 0, 1, 2) if self.use_tta else (0,)
            k_parts, k_w = [], []
            if self.key_model is not None:
                k_parts.append(self._predict_key_model(self.key_model, cqt, shifts))
                k_w.append(self.key_weights["keynet"])
            if self.key_crnn is not None:
                k_parts.append(self._predict_key_model(self.key_crnn, cqt, shifts))
                k_w.append(self.key_weights["keycrnn"])
            if mode == "hybrid":
                if ess_key_p is not None:
                    k_parts.append(ess_key_p)
                    k_w.append(self.key_weights["essentia"])
                k_parts.append(dsp_key.probs)
                k_w.append(self.key_weights["dsp"])
            w_sum = sum(k_w) + 1e-12
            key_probs = sum((w / w_sum) * p for w, p in zip(k_w, k_parts)).astype(np.float32)

        best_key_id = int(np.argmax(key_probs))
        key_conf = float(key_probs[best_key_id])
        top3_k_idx = np.argsort(key_probs)[::-1][:3]
        key_top3 = [(key_id_to_name(int(i)), round(float(key_probs[i]), 3)) for i in top3_k_idx]

        # ---- BPM Ensemble ----
        if mode == "dsp":
            bpm_probs = dsp_bpm.probs
        else:
            rates = (0.96, 1.0, 1.04) if self.use_tta else (1.0,)
            b_parts, b_w = [], []
            if self.tempo_model is not None:
                b_parts.append(self._predict_tempo_model(self.tempo_model, onset, rates))
                b_w.append(self.tempo_weights["temponet"])
            if self.tempo_v2 is not None:
                b_parts.append(self._predict_tempo_model(self.tempo_v2, onset, rates))
                b_w.append(self.tempo_weights["temponet_v2"])
            if mode == "hybrid":
                if ess_bpm_p is not None:
                    b_parts.append(ess_bpm_p)
                    b_w.append(self.tempo_weights["essentia"])
                b_parts.append(dsp_bpm.probs)
                b_w.append(self.tempo_weights["dsp"])
            w_sum = sum(b_w) + 1e-12
            bpm_probs = sum((w / w_sum) * p for w, p in zip(b_w, b_parts)).astype(np.float32)

        raw_bpm = _probs_to_bpm(bpm_probs)
        best_bpm = _apply_bpm_range(raw_bpm, bpm_probs, bpm_range)
        best_idx = int(np.argmax(bpm_probs))
        lo, hi = max(0, best_idx - 2), min(len(bpm_probs), best_idx + 3)
        bpm_conf = float(bpm_probs[lo:hi].sum())

        sorted_b = np.argsort(bpm_probs)[::-1]
        bpm_top3: List[Tuple[float, float]] = []
        for idx in sorted_b:
            cand = float(BPM_GRID[idx])
            if all(abs(cand - prev[0]) >= 4.0 for prev in bpm_top3):
                p_lo, p_hi = max(0, idx - 2), min(len(bpm_probs), idx + 3)
                bpm_top3.append((cand, round(float(bpm_probs[p_lo:p_hi].sum()), 3)))
            if len(bpm_top3) == 3:
                break

        return AnalysisResult(
            file=file_label,
            key=key_id_to_name(best_key_id),
            camelot=key_id_to_camelot(best_key_id),
            key_confidence=round(key_conf, 3),
            key_top3=key_top3,
            bpm=round(best_bpm, 1),
            bpm_int=int(round(best_bpm)),
            bpm_confidence=round(bpm_conf, 3),
            bpm_half=round(best_bpm / 2.0, 1),
            bpm_double=round(best_bpm * 2.0, 1),
            bpm_top3=bpm_top3,
            tuning_cents=round(dsp_key.tuning_cents, 1),
            mode=mode,
        )

    def analyze_file(self, path: str | Path, mode: str = "hybrid", bpm_range: str = "auto") -> AnalysisResult:
        p = Path(path)
        y22 = load_audio(p, sr=SR, max_duration=150.0)
        y44 = load_audio(p, sr=44100, max_duration=150.0) if (mode == "hybrid" and self.use_essentia) else None
        return self.analyze_audio(y22, sr=SR, file_label=p.name, mode=mode, bpm_range=bpm_range, y_44k=y44)
