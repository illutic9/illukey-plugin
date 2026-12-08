import os
import re
import shutil
import sys
from pathlib import Path
from urllib.parse import urlparse

from PySide6.QtCore import QMimeData, QPointF, QRectF, QSize, Qt, QThread, QUrl, Signal
from PySide6.QtGui import (
    QBrush, QColor, QDesktopServices, QDrag, QIcon, QLinearGradient, QPainter,
    QPen, QPixmap,
)
from PySide6.QtWidgets import (
    QAbstractItemView, QApplication, QComboBox, QDialog, QFileDialog,
    QHBoxLayout, QLabel, QLineEdit, QListWidget, QListWidgetItem, QMessageBox,
    QPushButton, QVBoxLayout, QWidget,
)
import yt_dlp

from analysis import analyze

# Bản đóng gói: dùng ffmpeg và deno đi kèm trong app
if getattr(sys, "frozen", False):
    os.environ["PATH"] = sys._MEIPASS + os.pathsep + os.environ.get("PATH", "")
# App Windows không có cửa sổ dòng lệnh nên stdout/stderr là None
if sys.stdout is None:
    sys.stdout = open(os.devnull, "w", encoding="utf-8")
if sys.stderr is None:
    sys.stderr = open(os.devnull, "w", encoding="utf-8")

# ===== CHỖ DỄ SỬA =====
APP_NAME = "ILLUKEY by blf.illutic"
INSTAGRAM_URL = "https://www.instagram.com/blf.illutic/"
DONATE_TEXT = "Ủng hộ ILLUKEY"          # tiêu đề cửa sổ donate
DONATE_BUTTON = "♥ Donate"              # chữ trên nút
DONATE_IMAGE = "donate_qr.png"          # ảnh QR (nằm cạnh app.py)
WINDOW_SIZE = (760, 600)
# =======================

# Giữ nguyên thư mục cũ để không mất file đã tải
OUT_DIR = Path.home() / "Music" / "YT2FL"
BASE_DIR = Path(getattr(sys, "_MEIPASS", Path(__file__).parent))
AUDIO_EXT = {".mp3", ".wav", ".flac", ".m4a", ".aac", ".ogg", ".aif", ".aiff"}
HOSTS = {"youtube.com", "www.youtube.com", "m.youtube.com",
         "music.youtube.com", "youtu.be"}


def is_youtube(url):
    p = urlparse(url)
    return p.scheme in ("http", "https") and p.hostname in HOSTS


TAG = re.compile(r"_(\d+)bpm_([A-G]#?m?)$")


def read_tag(path):
    """Trả về (bpm, key) ghi trong tên file, hoặc None."""
    m = TAG.search(Path(path).stem)
    return (int(m.group(1)), m.group(2)) if m else None


def tag_file(path, bpm, key):
    """Đổi tên file thành ..._140bpm_F#m.ext, trả về đường dẫn mới."""
    p = Path(path)
    new = p.with_name(f"{TAG.sub('', p.stem)}_{bpm}bpm_{key}{p.suffix}")
    p.replace(new)
    return str(new)


def describe(bpm, key):
    name = key[:-1] + " minor" if key.endswith("m") else key + " major"
    return f"{bpm} BPM · {name}"


def audio_files(urls):
    """Lấy đường dẫn file nhạc từ danh sách kéo thả (thư mục thì lấy file nhạc bên trong)."""
    out = []
    for url in urls:
        if not url.isLocalFile():
            continue
        p = Path(url.toLocalFile())
        if p.is_dir():
            out += sorted(x for x in p.iterdir()
                          if x.is_file() and x.suffix.lower() in AUDIO_EXT)
        elif p.suffix.lower() in AUDIO_EXT:
            out.append(p)
    return out


def instagram_icon(size=64):
    """Vẽ logo Instagram bằng code, khỏi cần file ảnh."""
    pm = QPixmap(size, size)
    pm.fill(Qt.transparent)
    p = QPainter(pm)
    p.setRenderHint(QPainter.Antialiasing)
    grad = QLinearGradient(0, size, size, 0)
    grad.setColorAt(0.0, QColor("#feda75"))
    grad.setColorAt(0.35, QColor("#fa7e1e"))
    grad.setColorAt(0.6, QColor("#d62976"))
    grad.setColorAt(1.0, QColor("#4f5bd5"))
    p.setBrush(QBrush(grad))
    p.setPen(Qt.NoPen)
    p.drawRoundedRect(QRectF(0, 0, size, size), size * 0.28, size * 0.28)
    pen = QPen(QColor("white"), size * 0.07)
    p.setPen(pen)
    p.setBrush(Qt.NoBrush)
    p.drawRoundedRect(QRectF(size * 0.2, size * 0.2, size * 0.6, size * 0.6),
                      size * 0.18, size * 0.18)
    p.drawEllipse(QPointF(size / 2, size / 2), size * 0.14, size * 0.14)
    p.setPen(Qt.NoPen)
    p.setBrush(QColor("white"))
    p.drawEllipse(QPointF(size * 0.69, size * 0.31), size * 0.04, size * 0.04)
    p.end()
    return QIcon(pm)


class DonateDialog(QDialog):
    def __init__(self, parent):
        super().__init__(parent)
        self.setWindowTitle(DONATE_TEXT)
        pm = QPixmap(str(BASE_DIR / DONATE_IMAGE))
        label = QLabel()
        if pm.isNull():
            label.setText("Không tìm thấy ảnh " + DONATE_IMAGE)
        else:
            label.setPixmap(pm.scaled(440, 440, Qt.KeepAspectRatio,
                                      Qt.SmoothTransformation))
        label.setAlignment(Qt.AlignCenter)
        lay = QVBoxLayout(self)
        lay.addWidget(label)


class Analyzer(QThread):
    started_file = Signal(str)  # tên file đang dò
    done = Signal(str, str)     # đường dẫn cũ, đường dẫn mới
    failed = Signal(str)

    def __init__(self, paths):
        super().__init__()
        self.paths = paths

    def run(self):
        for path in self.paths:
            self.started_file.emit(os.path.basename(path))
            try:
                self.done.emit(path, tag_file(path, *analyze(path)))
            except Exception as e:
                self.failed.emit(f"{os.path.basename(path)}: {e}")


class Downloader(QThread):
    status = Signal(str)
    done = Signal(str)
    failed = Signal(str)

    def __init__(self, url, fmt):
        super().__init__()
        self.url, self.fmt = url, fmt

    def progress(self, d):
        if d["status"] == "downloading":
            self.status.emit("Đang tải " + d.get("_percent_str", "").strip())
        elif d["status"] == "finished":
            self.status.emit("Đang chuyển định dạng...")

    def run(self):
        pp = {"key": "FFmpegExtractAudio", "preferredcodec": self.fmt}
        if self.fmt == "mp3":
            pp["preferredquality"] = "320"
        opts = {
            "format": "bestaudio/best",
            "noplaylist": True,
            "outtmpl": str(OUT_DIR / "%(title).150B [%(id)s].%(ext)s"),
            "windowsfilenames": True,  # bỏ ký tự Windows không cho đặt tên file
            "postprocessors": [pp],
            "progress_hooks": [self.progress],
            "quiet": True,
            "noprogress": True,
            "color": "never",
        }
        try:
            OUT_DIR.mkdir(parents=True, exist_ok=True)
            with yt_dlp.YoutubeDL(opts) as ydl:
                info = ydl.extract_info(self.url, download=True)
                path = Path(ydl.prepare_filename(info)).with_suffix("." + self.fmt)
            if not path.exists():
                raise RuntimeError("Không tìm thấy file sau khi chuyển đổi")
            self.status.emit("Đang dò BPM và key...")
            try:
                path = tag_file(path, *analyze(path))
            except Exception as e:  # dò lỗi thì vẫn giữ file đã tải
                self.status.emit(f"Không dò được BPM/key: {e}")
            self.done.emit(str(path))
        except Exception as e:
            self.failed.emit(str(e))


class FileList(QListWidget):
    """Danh sách file: kéo ra ngoài vào FL, kéo file nhạc từ ngoài vào để dò BPM/key."""

    dropped = Signal(list)  # danh sách Path file nhạc được thả vào

    def __init__(self):
        super().__init__()
        self.setDragEnabled(True)
        self.setAcceptDrops(True)
        self.setDragDropMode(QAbstractItemView.DragDrop)
        self.setSelectionMode(QAbstractItemView.ExtendedSelection)

    def add_file(self, path):
        for i in range(self.count()):
            if self.item(i).data(Qt.UserRole) == path:
                self.takeItem(i)
                break
        item = QListWidgetItem(os.path.basename(path))
        item.setData(Qt.UserRole, path)
        self.insertItem(0, item)

    def replace_path(self, old, new):
        for i in range(self.count()):
            if self.item(i).data(Qt.UserRole) == old:
                self.item(i).setData(Qt.UserRole, new)
                self.item(i).setText(os.path.basename(new))
                return

    def startDrag(self, actions):
        urls = [QUrl.fromLocalFile(i.data(Qt.UserRole))
                for i in self.selectedItems()]
        if not urls:
            return
        mime = QMimeData()
        mime.setUrls(urls)
        drag = QDrag(self)
        drag.setMimeData(mime)
        drag.exec(Qt.CopyAction)

    # Thả file từ ngoài vào (không nhận lại chính file đang kéo từ danh sách này)
    def dragEnterEvent(self, e):
        if e.source() is not self and e.mimeData().hasUrls():
            e.acceptProposedAction()
        else:
            e.ignore()

    def dragMoveEvent(self, e):
        self.dragEnterEvent(e)

    def dropEvent(self, e):
        if e.source() is self or not e.mimeData().hasUrls():
            e.ignore()
            return
        files = audio_files(e.mimeData().urls())
        e.acceptProposedAction()
        if files:
            self.dropped.emit(files)


class Window(QWidget):
    def __init__(self):
        super().__init__()
        self.setWindowTitle(APP_NAME)
        self.setWindowFlag(Qt.WindowStaysOnTopHint)
        self.setAcceptDrops(True)  # thả ở đâu trong cửa sổ cũng nhận
        self.resize(*WINDOW_SIZE)
        self.worker = None
        self.analyzer = None
        self.queue = []  # file đang chờ dò

        self.url = QLineEdit(placeholderText="Dán link YouTube vào đây")
        self.fmt = QComboBox()
        self.fmt.addItems(["mp3", "wav"])
        self.btn = QPushButton("Tải")
        self.status = QLabel("Sẵn sàng")
        self.status.setWordWrap(True)
        self.files = FileList()
        self.files.dropped.connect(self.add_dropped)
        folder = QPushButton("Mở thư mục")
        pick = QPushButton("Chọn file nhạc...")

        row = QHBoxLayout()
        row.addWidget(self.url, 1)
        row.addWidget(self.fmt)
        row.addWidget(self.btn)
        hint = QLabel("Thả file nhạc vào đây (hoặc bấm Chọn file) để tự dò BPM và tông. "
                      "Bản gốc giữ nguyên, app dò trên bản sao.\n"
                      "Kéo file trong danh sách vào Playlist của FL Studio:")
        hint.setWordWrap(True)
        tools = QHBoxLayout()
        self.scan = QPushButton("Dò BPM/Key")
        half = QPushButton("BPM ÷2")
        double = QPushButton("BPM x2")
        for b in (pick, self.scan, half, double):
            tools.addWidget(b)

        layout = QVBoxLayout(self)
        layout.addLayout(row)
        layout.addWidget(hint)
        layout.addWidget(self.files, 1)
        layout.addLayout(tools)
        layout.addWidget(folder)
        layout.addWidget(self.status)

        donate = QPushButton(DONATE_BUTTON)
        insta = QPushButton()
        insta.setIcon(instagram_icon())
        insta.setIconSize(QSize(28, 28))
        insta.setToolTip(INSTAGRAM_URL)
        insta.setFlat(True)
        insta.setCursor(Qt.PointingHandCursor)
        brand = QLabel(APP_NAME)
        bottom = QHBoxLayout()
        bottom.addWidget(brand)
        bottom.addStretch(1)
        bottom.addWidget(donate)
        bottom.addWidget(insta)
        layout.addLayout(bottom)
        donate.clicked.connect(lambda: DonateDialog(self).exec())
        insta.clicked.connect(
            lambda: QDesktopServices.openUrl(QUrl(INSTAGRAM_URL)))

        self.btn.clicked.connect(self.start)
        self.url.returnPressed.connect(self.start)
        folder.clicked.connect(self.open_folder)
        pick.clicked.connect(self.choose_files)
        self.scan.clicked.connect(self.scan_selected)
        half.clicked.connect(lambda: self.scale_bpm(0.5))
        double.clicked.connect(lambda: self.scale_bpm(2))
        self.files.currentItemChanged.connect(self.show_tag)

        OUT_DIR.mkdir(parents=True, exist_ok=True)
        old = [p for p in OUT_DIR.iterdir() if p.suffix.lower() in (".mp3", ".wav")]
        for p in sorted(old, key=lambda p: p.stat().st_mtime):
            self.files.add_file(str(p))
        if not shutil.which("ffmpeg"):
            self.status.setText("Thiếu ffmpeg")

    # --- kéo thả vào cửa sổ ---
    def dragEnterEvent(self, e):
        if e.mimeData().hasUrls():
            e.acceptProposedAction()

    def dropEvent(self, e):
        files = audio_files(e.mimeData().urls())
        e.acceptProposedAction()
        if files:
            self.add_dropped(files)
        else:
            self.status.setText("Không thấy file nhạc (mp3, wav, flac, m4a, ogg, aiff)")

    def choose_files(self):
        exts = " ".join("*" + x for x in sorted(AUDIO_EXT))
        names, _ = QFileDialog.getOpenFileNames(
            self, "Chọn file nhạc", str(Path.home() / "Music"), f"Nhạc ({exts})")
        if names:
            self.add_dropped([Path(n) for n in names])

    def add_dropped(self, paths):
        """Chép file vào thư mục của app rồi dò BPM/key trên bản sao."""
        OUT_DIR.mkdir(parents=True, exist_ok=True)
        todo = []
        for src in paths:
            src = Path(src)
            dest = OUT_DIR / src.name
            try:
                if not dest.exists():  # cùng tên đã có thì dùng lại bản đó
                    shutil.copy2(src, dest)
            except OSError as e:
                self.status.setText(f"Lỗi chép {src.name}: {e}")
                continue
            self.files.add_file(str(dest))
            if read_tag(dest) is None:
                todo.append(str(dest))
        if todo:
            self.analyze_paths(todo)
        elif paths:
            self.status.setText("File đã có sẵn BPM/key trong tên")

    def analyze_paths(self, paths):
        self.queue += [p for p in paths if p not in self.queue]
        if self.analyzer and self.analyzer.isRunning():
            self.status.setText(f"Đang dò, còn {len(self.queue)} file chờ")
            return
        self.run_queue()

    def run_queue(self):
        if not self.queue:
            return
        batch, self.queue = self.queue, []
        self.analyzer = Analyzer(batch)
        self.analyzer.started_file.connect(
            lambda n: self.status.setText("Đang dò BPM và key: " + n))
        self.analyzer.done.connect(self.on_scanned)
        self.analyzer.failed.connect(lambda m: self.status.setText("Lỗi: " + m))
        self.analyzer.finished.connect(self.run_queue)
        self.analyzer.start()

    # --- còn lại ---
    def open_folder(self):
        QDesktopServices.openUrl(QUrl.fromLocalFile(str(OUT_DIR)))

    def show_tag(self, item, _=None):
        tag = item and read_tag(item.data(Qt.UserRole))
        if tag:
            self.status.setText(describe(*tag))

    def confirm_rename(self):
        return QMessageBox.question(
            self, "Đổi tên file?",
            "File sẽ được đổi tên. Project FL nào đang dùng file này "
            "sẽ báo thiếu file. Tiếp tục?") == QMessageBox.Yes

    def busy(self):
        return any(t and t.isRunning() for t in (self.worker, self.analyzer))

    def scan_selected(self):
        paths = [i.data(Qt.UserRole) for i in self.files.selectedItems()]
        if self.busy() or not paths:
            self.status.setText("Chọn file trước, hoặc đợi tác vụ đang chạy")
            return
        if not self.confirm_rename():
            return
        self.analyze_paths(paths)

    def on_scanned(self, old, new):
        self.files.replace_path(old, new)
        tag = read_tag(new)
        if tag:
            self.status.setText(describe(*tag))

    def scale_bpm(self, factor):
        item = self.files.currentItem()
        tag = item and read_tag(item.data(Qt.UserRole))
        if self.busy() or not tag or not self.confirm_rename():
            return
        old = item.data(Qt.UserRole)
        try:
            new = tag_file(old, round(tag[0] * factor), tag[1])
        except OSError as e:
            self.status.setText(f"Lỗi: {e}")
            return
        self.on_scanned(old, new)

    def start(self):
        self.begin_download(self.url.text().strip())

    def begin_download(self, url):
        if self.busy():
            return
        if not is_youtube(url):
            self.status.setText("Link không phải YouTube")
            return
        self.btn.setEnabled(False)
        self.status.setText("Đang lấy thông tin...")
        self.worker = Downloader(url, self.fmt.currentText())
        self.worker.status.connect(self.status.setText)
        self.worker.done.connect(self.on_done)
        self.worker.failed.connect(lambda m: self.status.setText("Lỗi: " + m))
        self.worker.finished.connect(lambda: self.btn.setEnabled(True))
        self.worker.start()

    def on_done(self, path):
        self.files.add_file(path)
        self.url.clear()
        tag = read_tag(path)
        self.status.setText("Xong: " + describe(*tag) if tag
                            else "Đã tải, nhưng không dò được BPM/key")


if __name__ == "__main__":
    app = QApplication(sys.argv)
    w = Window()
    w.show()
    sys.exit(app.exec())
