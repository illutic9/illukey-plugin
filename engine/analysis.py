"""Dò BPM và Key bằng mô hình custom KeyBPM-Lab v2 (KeyNet + KeyCRNN + TempoNet + TempoNetV2 + DSP v2)."""
import os
import shutil
import sys
from pathlib import Path

_engine = None


def _user_data_dir() -> Path:
    if sys.platform == "win32":
        base = Path(os.environ.get("APPDATA", Path.home() / "AppData" / "Roaming"))
    elif sys.platform == "darwin":
        base = Path.home() / "Library" / "Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local" / "share"))
    return base / "ILLUKEY"


def _find_checkpoint_dir() -> Path:
    bundled = None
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
            bundled = c
            break

    # Nếu có file model được cập nhật tăng dần trong <dataDir>/overrides/checkpoints,
    # tự động bổ sung các file chưa đổi từ bản gốc để luôn đủ bộ model mà không phải tải lại file cũ.
    override_dir = _user_data_dir() / "overrides" / "checkpoints"
    if override_dir.is_dir() and any(override_dir.iterdir()):
        if bundled is not None:
            for item in bundled.iterdir():
                dst = override_dir / item.name
                if item.is_file() and not dst.exists():
                    try:
                        shutil.copy2(item, dst)
                    except OSError:
                        pass
        if (override_dir / "keynet_best.pt").exists():
            return override_dir

    return bundled if bundled is not None else candidates[0]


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
    """Trả về (bpm: float|int, key: str) chuẩn ILLUKEY (làm tròn bước 0.5 BPM, ví dụ 72.5 hoặc 140)."""
    eng = _get_engine()
    res = eng.analyze_file(path, mode="hybrid", bpm_range="auto")
    bpm_half = round(float(res.bpm) * 2.0) / 2.0
    bpm_val = int(bpm_half) if bpm_half.is_integer() else bpm_half
    return bpm_val, str(res.key)


if __name__ == "__main__":  # python analysis.py file1.mp3 file2.mp3 ...
    for p in sys.argv[1:]:
        print(*analyze(p, print), Path(p).name)
