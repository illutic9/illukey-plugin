"""ILLUKEY engine — CLI độc lập cho plugin ILLUKEY.

Lệnh:
    illukey-engine analyze <file> [<file> ...]
    illukey-engine download <url> <mp3|wav>
    illukey-engine version
    illukey-engine selftest

Giao thức: mỗi dòng stdout là MỘT object JSON (UTF-8, kết thúc bằng '\n').
Mọi log khác (torch, yt-dlp, tqdm...) bị chuyển vào file engine.log trong
thư mục dữ liệu ILLUKEY, để stdout chỉ còn JSON sạch cho plugin đọc.

Các event:
    {"event":"start","file":...}
    {"event":"status","stage":"download|convert|analyze","text":...}
    {"event":"progress","stage":"download","percent":42.5,"text":...}
    {"event":"downloaded","path":...,"title":...}
    {"event":"result","ok":true,"file":...,"bpm":140,"key":"F#m","bpm_method":"beat_this|fallback"}
    {"event":"result","ok":false,"file":...,"error":...}
    {"event":"error","error":...}            (lỗi cả lệnh, ví dụ tải YouTube hỏng)
    {"event":"version",...}
    {"event":"done","ok":true|false}

Thuật toán dò BPM/key nằm nguyên trong analysis.py (không sửa).
"""
import json
import os
import subprocess
import sys
import time
from pathlib import Path
from urllib.parse import parse_qs, urlencode, urlparse, urlunparse

VERSION = "1.3.0"

# Mặc định giữ nguyên thư mục cũ của app desktop để không mất file đã tải
DEFAULT_OUT_DIR = Path.home() / "Music" / "YT2FL"
HOSTS = {"youtube.com", "www.youtube.com", "m.youtube.com",
         "music.youtube.com", "youtu.be"}


def data_dir():
    if sys.platform == "win32":
        base = Path(os.environ.get("APPDATA", Path.home() / "AppData" / "Roaming"))
    elif sys.platform == "darwin":
        base = Path.home() / "Library" / "Application Support"
    else:
        base = Path(os.environ.get("XDG_DATA_HOME", Path.home() / ".local" / "share"))
    return base / "ILLUKEY"


def get_out_dir():
    """Đọc thư mục lưu tùy chỉnh từ <dataDir>/output_dir.txt; mặc định ~/Music/YT2FL."""
    try:
        cfg = data_dir() / "output_dir.txt"
        if cfg.is_file():
            raw = cfg.read_text(encoding="utf-8").strip()
            if raw:
                return Path(raw)
    except OSError:
        pass
    return DEFAULT_OUT_DIR


def engine_dir():
    if getattr(sys, "frozen", False):
        return Path(sys.executable).resolve().parent
    return Path(__file__).resolve().parent


def setup_env():
    """ffmpeg/ffprobe/deno nằm cạnh file chạy engine; hỗ trợ thư mục overrides/ cho cập nhật tăng dần."""
    d = engine_dir()
    extra = [str(d), str(d / "bin")]
    if hasattr(sys, "_MEIPASS"):
        extra.append(sys._MEIPASS)
    os.environ["PATH"] = os.pathsep.join(extra + [os.environ.get("PATH", "")])

    # Ưu tiên code Python được cập nhật tăng dần trong <dataDir>/overrides/scripts
    overrides_scripts = data_dir() / "overrides" / "scripts"
    if overrides_scripts.is_dir():
        sp = str(overrides_scripts)
        if sp not in sys.path:
            sys.path.insert(0, sp)

    # torch.hub tìm checkpoint tại $TORCH_HOME/hub/checkpoints/beat_this-final0.ckpt
    torch_home = d / "torch_home"
    if torch_home.is_dir() and not os.environ.get("TORCH_HOME"):
        os.environ["TORCH_HOME"] = str(torch_home)
    os.environ.setdefault("PYTHONIOENCODING", "utf-8")


def is_youtube(url):
    p = urlparse(url)
    return p.scheme in ("http", "https") and p.hostname in HOSTS


def clean_youtube_url(url):
    """Chuẩn hoá link YouTube: chặn link trang tìm kiếm và bỏ &list=RD... (YouTube Mix/Radio)."""
    p = urlparse(url.strip())
    if p.path.rstrip("/") == "/results":
        raise ValueError("Đây là link trang tìm kiếm YouTube. Hãy mở 1 video cụ thể rồi copy link!")
    qs = parse_qs(p.query)
    if "v" in qs and qs["v"]:
        # Chỉ giữ lại tham số v=<id> để tránh lỗi YouTube Mix/Radio (list=RD...)
        clean_q = urlencode({"v": qs["v"][0]})
        return urlunparse((p.scheme, p.netloc, p.path, "", clean_q, ""))
    return url.strip()


class Channel:
    """Giữ stdout thật cho JSON; mọi thứ khác ghi vào engine.log."""

    def __init__(self):
        self.out = None
        log_path = None
        try:
            ddir = data_dir()
            ddir.mkdir(parents=True, exist_ok=True)
            log_path = ddir / "engine.log"
            if log_path.exists() and log_path.stat().st_size > 2_000_000:
                log_path.replace(ddir / "engine.old.log")
        except OSError:
            log_path = None
        try:
            fd = os.dup(1)
            self.out = os.fdopen(fd, "w", encoding="utf-8", buffering=1, newline="\n")
        except OSError:
            self.out = sys.__stdout__
        try:
            self.log = open(log_path, "a", encoding="utf-8", buffering=1) if log_path \
                else open(os.devnull, "w", encoding="utf-8")
        except OSError:
            self.log = open(os.devnull, "w", encoding="utf-8")
        # thư viện in ra fd 1/2 (kể cả code C) đều vào log, không làm bẩn JSON
        for fd in (1, 2):
            try:
                os.dup2(self.log.fileno(), fd)
            except OSError:
                pass
        sys.stdout = self.log
        sys.stderr = self.log
        self.log.write(f"\n=== {time.strftime('%Y-%m-%d %H:%M:%S')} {' '.join(sys.argv[1:])}\n")

    def emit(self, **kw):
        if self.out is None:
            return
        try:
            self.out.write(json.dumps(kw, ensure_ascii=False) + "\n")
            self.out.flush()
        except (OSError, ValueError):
            pass


def error_text(e):
    if isinstance(e, subprocess.CalledProcessError):
        tail = (e.stderr or b"")
        if isinstance(tail, bytes):
            tail = tail.decode("utf-8", "replace")
        tail = tail.strip().splitlines()[-1:] or [""]
        return f"ffmpeg không đọc được file ({tail[0]})".strip()
    if isinstance(e, FileNotFoundError) and "ffmpeg" in str(e):
        return "Thiếu ffmpeg trong thư mục engine"
    return str(e) or e.__class__.__name__


def analyze_one(ch, path):
    from analysis import analyze  # nạp chậm: numpy/torch chỉ khi cần
    notes = []
    try:
        bpm, key = analyze(path, notes.append)
    except Exception as e:  # noqa: BLE001 — báo về plugin, không crash
        ch.emit(event="result", ok=False, file=str(path), error=error_text(e))
        return False
    bpm_num = round(float(bpm) * 2.0) / 2.0
    bpm_out = int(bpm_num) if bpm_num.is_integer() else bpm_num
    ch.emit(event="result", ok=True, file=str(path), bpm=bpm_out, key=str(key),
            bpm_method="keybpm_v2",
            note=notes[0] if notes else "")
    return True


def cmd_analyze(ch, paths):
    ok = True
    for i, p in enumerate(paths):
        ch.emit(event="start", file=p, index=i, total=len(paths))
        ok = analyze_one(ch, p) and ok
    return ok


def cmd_download(ch, url, fmt):
    if fmt not in ("mp3", "wav"):
        ch.emit(event="error", error="Định dạng phải là mp3 hoặc wav")
        return False
    if not is_youtube(url):
        ch.emit(event="error", error="Link không phải YouTube")
        return False
    try:
        url = clean_youtube_url(url)
    except ValueError as e:
        ch.emit(event="error", error=str(e))
        return False
    import yt_dlp

    out_dir = get_out_dir()

    last = [0.0]

    def progress(d):
        if d.get("status") == "downloading":
            now = time.monotonic()
            if now - last[0] < 0.2:
                return
            last[0] = now
            total = d.get("total_bytes") or d.get("total_bytes_estimate")
            done = d.get("downloaded_bytes") or 0
            pct = round(100.0 * done / total, 1) if total else None
            ch.emit(event="progress", stage="download", percent=pct,
                    text="Đang tải " + (d.get("_percent_str") or "").strip())
        elif d.get("status") == "finished":
            ch.emit(event="status", stage="convert", text="Đang chuyển định dạng...")

    # Giữ nguyên tuỳ chọn yt-dlp của app desktop
    pp = {"key": "FFmpegExtractAudio", "preferredcodec": fmt}
    if fmt == "mp3":
        pp["preferredquality"] = "320"
    opts = {
        "format": "bestaudio/best",
        "noplaylist": True,
        "outtmpl": str(out_dir / "%(title).150B [%(id)s].%(ext)s"),
        "windowsfilenames": True,
        "postprocessors": [pp],
        "progress_hooks": [progress],
        "quiet": True,
        "noprogress": True,
        "color": "never",
    }
    try:
        out_dir.mkdir(parents=True, exist_ok=True)
        ch.emit(event="status", stage="download", text="Đang lấy thông tin...")
        with yt_dlp.YoutubeDL(opts) as ydl:
            info = ydl.extract_info(url, download=True)
            path = Path(ydl.prepare_filename(info)).with_suffix("." + fmt)
        if not path.exists():
            raise RuntimeError("Không tìm thấy file sau khi chuyển đổi")
    except Exception as e:  # noqa: BLE001
        msg = str(e)
        if msg.startswith("ERROR: "):
            msg = msg[7:]
        ch.emit(event="error", error=msg or e.__class__.__name__)
        return False
    ch.emit(event="downloaded", path=str(path), title=info.get("title") or path.stem)
    ch.emit(event="status", stage="analyze", text="Đang dò BPM và key...")
    analyze_one(ch, str(path))  # dò lỗi thì vẫn giữ file đã tải
    return True


def cmd_version(ch):
    import shutil
    d = engine_dir()
    ckpt = d / "checkpoints" / "keynet_best.pt"
    try:
        import keybpm.engine  # noqa: F401
        kb = True
    except Exception:  # noqa: BLE001
        kb = False
    try:
        import yt_dlp
        ytv = yt_dlp.version.__version__
    except Exception:  # noqa: BLE001
        ytv = None
    ch.emit(event="version", version=VERSION, python=sys.version.split()[0],
            frozen=bool(getattr(sys, "frozen", False)), engine_dir=str(d),
            keybpm_v2=kb, checkpoint=ckpt.exists(), yt_dlp=ytv,
            ffmpeg=shutil.which("ffmpeg"), ffprobe=shutil.which("ffprobe"),
            deno=shutil.which("deno"), out_dir=str(get_out_dir()))
    return True


def cmd_selftest(ch):
    """Tạo tiếng click 120 BPM + hợp âm La thứ, dò thử để kiểm tra bản cài."""
    import tempfile
    import wave
    import numpy as np
    sr = 22050
    t = np.arange(sr * 20) / sr
    y = 0.15 * sum(np.sin(2 * np.pi * f * t) for f in (220.0, 261.63, 329.63))
    for k in range(40):  # 120 BPM -> 0.5 s
        s = int(k * 0.5 * sr)
        n = np.arange(min(800, len(y) - s))
        y[s:s + len(n)] += 0.8 * np.exp(-n / 120.0) * np.sin(2 * np.pi * 1000 * n / sr)
    y = np.clip(y / np.abs(y).max() * 0.9, -1, 1)
    tmp = Path(tempfile.gettempdir()) / "illukey_selftest.wav"
    with wave.open(str(tmp), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(sr)
        w.writeframes((y * 32767).astype("<i2").tobytes())
    ok = analyze_one(ch, str(tmp))
    try:
        tmp.unlink()
    except OSError:
        pass
    return ok


USAGE = ("Dùng: illukey-engine analyze <file>... | download <url> <mp3|wav> | "
         "version | selftest")


def main(argv):
    setup_env()
    ch = Channel()
    if not argv:
        ch.emit(event="error", error=USAGE)
        ch.emit(event="done", ok=False)
        return 2
    cmd, args = argv[0], argv[1:]
    try:
        if cmd == "analyze" and args:
            ok = cmd_analyze(ch, args)
        elif cmd == "download" and len(args) == 2:
            ok = cmd_download(ch, args[0], args[1].lower())
        elif cmd == "version":
            ok = cmd_version(ch)
        elif cmd == "selftest":
            ok = cmd_selftest(ch)
        else:
            ch.emit(event="error", error=USAGE)
            ch.emit(event="done", ok=False)
            return 2
    except Exception as e:  # noqa: BLE001
        import traceback
        traceback.print_exc()
        ch.emit(event="error", error=error_text(e))
        ok = False
    ch.emit(event="done", ok=bool(ok))
    return 0 if ok else 1


if __name__ == "__main__":
    # PyInstaller + multiprocessing (torch) cần dòng này trên Windows
    import multiprocessing
    multiprocessing.freeze_support()
    sys.exit(main(sys.argv[1:]))
