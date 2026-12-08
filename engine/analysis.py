"""Dò BPM và key bằng numpy + ffmpeg."""
import subprocess
from pathlib import Path

SR = 22050
NOTES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
# Hồ sơ độ nổi của từng nốt trong giọng trưởng / thứ
MAJOR = [6.6, 2.0, 3.5, 2.3, 4.6, 4.0, 2.5, 5.2, 2.4, 3.8, 2.3, 3.4]
MINOR = [6.5, 2.7, 3.5, 5.4, 2.6, 3.5, 2.5, 5.2, 4.0, 2.7, 4.3, 3.2]


def load(path, sr=SR):
    import numpy as np
    raw = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", str(path), "-t", "240",
         "-ac", "1", "-ar", str(sr), "-f", "f32le", "-"],
        capture_output=True, check=True,
        # không nháy cửa sổ đen trên Windows
        creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)).stdout
    y = np.frombuffer(raw, dtype=np.float32)
    if len(y) < sr * 5 or np.abs(y).max() < 1e-4:
        raise ValueError("File quá ngắn hoặc im lặng")
    return y


def frames(y, size, hop):
    """Phổ biên độ theo từng khối để đỡ tốn RAM."""
    import numpy as np
    view = np.lib.stride_tricks.sliding_window_view(y, size)[::hop]
    win = np.hanning(size)
    for i in range(0, len(view), 256):
        yield np.abs(np.fft.rfft(view[i:i + 256] * win, axis=1))


def detect_bpm(y):
    import numpy as np
    hop = 256
    spec = np.concatenate([np.log1p(10 * s).astype(np.float32)
                           for s in frames(y, 1024, hop)])
    onset = np.maximum(np.diff(spec, axis=0), 0).sum(axis=1)
    k = int(SR / hop)  # trừ nền khoảng 1 giây
    onset = onset - np.convolve(onset, np.ones(k) / k, mode="same")
    onset = np.maximum(onset, 0)
    t = np.arange(len(onset)) / (SR / hop)
    # đo độ khớp của từng nhịp với chuỗi tiếng gõ (Fourier)
    bpms = np.arange(70, 200.05, 0.1)
    score = np.array([abs(np.dot(onset, np.exp(-2j * np.pi * b / 60 * t)))
                      for b in bpms])
    best = float(bpms[score.argmax()])
    if best > 165:  # nhịp đôi thì chia 2
        best /= 2
    return int(round(best))


def detect_key(y):
    import numpy as np
    size = 8192
    freqs = np.fft.rfftfreq(size, 1 / SR)
    band = (freqs >= 55) & (freqs <= 1000)
    midi = 69 + 12 * np.log2(freqs[band] / 440)
    tuned = []
    for s in frames(y, size, 4096):
        m = s[:, band]
        # chỉ giữ đỉnh phổ để bớt nhiễu từ trống
        peak = np.zeros_like(m, dtype=bool)
        peak[:, 1:-1] = (m[:, 1:-1] > m[:, :-2]) & (m[:, 1:-1] >= m[:, 2:])
        v = m * peak
        # mỗi khối góp ngang nhau, đoạn to không lấn át
        tuned.append((v / (v.sum(axis=1, keepdims=True) + 1e-9)).sum(axis=0))
    energy = np.sum(tuned, axis=0)
    # bù trường hợp bài lệch chuẩn A=440
    offset = np.angle(np.sum(energy * np.exp(2j * np.pi * midi))) / (2 * np.pi)
    pc = np.round(midi - offset).astype(int) % 12
    chroma = np.bincount(pc, weights=energy, minlength=12)

    best = max(
        (np.corrcoef(np.roll(profile, root), chroma)[0, 1], NOTES[root] + suffix)
        for profile, suffix in ((MAJOR, ""), (MINOR, "m"))
        for root in range(12))
    return best[1]


_tracker = None


def bpm_from_beats(beats):
    """BPM từ mốc các phách: lấy trung bình những khoảng cách gần trung vị."""
    import numpy as np
    gaps = np.diff(beats)
    if len(gaps) < 4:
        raise ValueError("Không tìm đủ phách")
    mid = np.median(gaps)
    good = gaps[np.abs(gaps - mid) < 0.15 * mid]
    return int(round(60 / float(good.mean())))


def detect_bpm_ai(y):
    """Đo BPM bằng Beat This (mô hình dò phách, ĐH JKU Linz)."""
    global _tracker
    if _tracker is None:
        from beat_this.inference import Audio2Beats
        _tracker = Audio2Beats(checkpoint_path="final0", device="cpu", dbn=False)
    beats, _ = _tracker(y.copy(), SR)
    return bpm_from_beats(beats)


def analyze(path, log=lambda msg: None):
    y = load(path)
    try:
        bpm = detect_bpm_ai(y)
    except Exception as e:  # thiếu thư viện hoặc chưa tải được mô hình
        log(f"Không dùng được Beat This ({e}), đo BPM theo cách cũ")
        # ghi lại để biết app có đang lùi về cách cũ không
        logfile = Path.home() / "Music" / "YT2FL" / "log.txt"
        logfile.parent.mkdir(parents=True, exist_ok=True)
        with open(logfile, "a", encoding="utf-8") as f:
            f.write(f"Beat This lỗi: {e!r}\n")
        bpm = detect_bpm(y)
    return bpm, detect_key(y)


if __name__ == "__main__":  # python analysis.py file1.mp3 file2.mp3 ...
    import sys
    for p in sys.argv[1:]:
        print(*analyze(p, print), p.rsplit("/", 1)[-1])
