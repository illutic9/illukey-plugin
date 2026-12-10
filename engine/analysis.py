"""Dò BPM và Key bằng mô hình custom KeyBPM-Lab v2 (KeyNet + KeyCRNN + TempoNet + TempoNetV2 + DSP v2)."""
import sys
from pathlib import Path

_engine = None


def _find_checkpoint_dir() -> Path:
    candidates = []
    if getattr(sys, "frozen", False):
        exe_dir = Path(sys.executable).resolve().parent
        candidates.append(exe_dir / "checkpoints")
        if hasattr(sys, "_MEIPASS"):
            candidates.append(Path(sys._MEIPASS) / "checkpoints")
    here = Path(__file__).resolve().parent
    candidates.append(here / "checkpoints")
    for c in candidates:
        if c.is_dir() and (c / "keynet_best.pt").exists():
            return c
    return candidates[0]


def _get_engine():
    global _engine
    if _engine is None:
        from keybpm.engine import HybridKeyBPMEngine
        _engine = HybridKeyBPMEngine(
            checkpoint_dir=_find_checkpoint_dir(),
            device="cpu",
            use_tta=True,
            use_essentia=False,
        )
    return _engine


def analyze(path, log=lambda msg: None):
    """Trả về (bpm: int, key: str) chuẩn ILLUKEY (ví dụ: (140, 'F#m'))."""
    eng = _get_engine()
    res = eng.analyze_file(path, mode="hybrid", bpm_range="auto")
    return int(res.bpm_int), str(res.key)


if __name__ == "__main__":  # python analysis.py file1.mp3 file2.mp3 ...
    for p in sys.argv[1:]:
        print(*analyze(p, print), Path(p).name)
