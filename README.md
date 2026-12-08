# ILLUKEY by blf.illutic — Plugin VST3 / AU

Plugin **pass-through** (không xử lý audio, độ trễ 0) cho FL Studio, Ableton Live, Reaper, Logic Pro... giúp:
- Tải nhạc từ YouTube (`mp3` 320kbps hoặc `wav`) bằng `yt-dlp + ffmpeg + deno` và tự dò BPM/Key.
- Thả file nhạc (`mp3, wav, flac, m4a, aac, ogg, aif, aiff` hoặc cả thư mục) vào cửa sổ plugin — plugin **chép bản sao** vào `~/Music/YT2FL` và đổi tên thành `Ten_140bpm_F#m.ext` (giữ nguyên bản gốc).
- Dò BPM bằng **Beat This** và dò Key bằng thuật toán chroma gốc trong `analysis.py`.
- Kéo thả trực tiếp 1 hoặc nhiều file từ danh sách trong plugin ra Playlist / Browser của DAW.
- Điều chỉnh nhanh `BPM ÷2` / `BPM x2` (có hộp thoại xác nhận đổi tên).
- Giao diện pixel art hoạt hình tông đen-vàng (kích thước cố định `640×480` logic), mascot tự thiết kế 100%, hộp thoại RPG chữ chạy typewriter, thanh tiến trình kiểu HP bar, nút Donate QR và Instagram.

---

## 1. Hướng dẫn cài đặt (1-click Installer — Khuyên dùng)

Chỉ cần tải đúng 1 file cài đặt cho hệ điều hành của bạn, bấm chạy và mở DAW quét plugin là dùng được ngay (đã tích hợp sẵn VST3/AU + Beat This AI + yt-dlp + FFmpeg + Deno):

- **Windows (64-bit):** tải và chạy **`ILLUKEY-Windows-Setup.exe`**
  - Tự cài `ILLUKEY.vst3` vào `C:\Program Files\Common Files\VST3\`
  - Tự cài `engine` vào `C:\ProgramData\ILLUKEY\engine`
  - Có mục gỡ cài đặt gọn gàng trong *Windows Settings → Apps*.
- **macOS (Apple Silicon — M1/M2/M3/M4):** tải và chạy **`ILLUKEY-macOS-arm64-Installer.pkg`**
  - Tự cài `ILLUKEY.vst3` vào `/Library/Audio/Plug-Ins/VST3/`
  - Tự cài `ILLUKEY.component` (AU) vào `/Library/Audio/Plug-Ins/Components/`
  - Tự cài `engine` vào `/Library/Application Support/ILLUKEY/engine`, tự cấp quyền chạy & làm mới cache AU.
  - *Lưu ý macOS Gatekeeper (do chưa ký Developer ID):* nếu bấm đúp `.pkg` bị macOS báo *"unidentified developer"*, hãy **nhấp chuột phải vào file `.pkg` → chọn Open → Open** (hoặc vào *System Settings → Privacy & Security → Open Anyway*).

### Cài thủ công (nếu tự build từ mã nguồn)

### Windows (64-bit)
1. Chép `ILLUKEY.vst3` vào:
   ```text
   C:\Program Files\Common Files\VST3\ILLUKEY.vst3
   ```
2. Chép thư mục `engine` vào:
   ```text
   %APPDATA%\ILLUKEY\engine
   ```
   (Ví dụ: `C:\Users\<TenBan>\AppData\Roaming\ILLUKEY\engine\illukey-engine.exe`)

### macOS (Apple Silicon — M1/M2/M3/M4)
1. Chép plugin vào thư mục hệ thống (hoặc thư mục người dùng `~/Library/Audio/Plug-Ins/...`):
   - **VST3:** `/Library/Audio/Plug-Ins/VST3/ILLUKEY.vst3`
   - **AU (Component):** `/Library/Audio/Plug-Ins/Components/ILLUKEY.component`
2. Chép thư mục `engine` vào:
   ```text
   ~/Library/Application Support/ILLUKEY/engine
   ```
   (Đường dẫn tới file chạy: `~/Library/Application Support/ILLUKEY/engine/illukey-engine`)

#### Nếu macOS báo "damaged" hoặc chặn chạy (Gatekeeper / ad-hoc signing)
Bản build mặc định dùng chữ ký **ad-hoc** (`codesign --force --deep --sign -`). Nếu tải từ mạng về bị macOS gắn cờ quarantine, mở **Terminal** và chạy:
```bash
xattr -cr "/Library/Audio/Plug-Ins/VST3/ILLUKEY.vst3"
xattr -cr "/Library/Audio/Plug-Ins/Components/ILLUKEY.component"
xattr -cr "$HOME/Library/Application Support/ILLUKEY/engine"
chmod +x "$HOME/Library/Application Support/ILLUKEY/engine/illukey-engine"
```
*(Nếu bạn chép vào `~/Library/Audio/Plug-Ins/...` thì thay `/Library/...` bằng `~/Library/...`.)*

Để ký lại ad-hoc thủ công sau khi sửa:
```bash
codesign --force --deep --sign - --timestamp=none "/Library/Audio/Plug-Ins/VST3/ILLUKEY.vst3"
codesign --force --deep --sign - --timestamp=none "/Library/Audio/Plug-Ins/Components/ILLUKEY.component"
```

---

## 2. Cách quét và mở plugin trong FL Studio

1. Mở FL Studio → menu **Options → Manage plugins** (Plugin Manager).
2. Kiểm tra trong danh sách **Plugin search paths** đã có thư mục VST3 chuẩn:
   - Windows: `C:\Program Files\Common Files\VST3`
   - macOS: `/Library/Audio/Plug-Ins/VST3` (hoặc `~/Library/Audio/Plug-Ins/VST3`)
3. Bấm **Find installed plugins** (nên bật *Verify plugins*).
4. Tìm **ILLUKEY** (loại *Effect / Fx*, hãng *blf.illutic*) và gắn sao yêu thích nếu muốn.
5. Gắn ILLUKEY vào bất kỳ **Mixer slot** nào (ví dụ Master hoặc một track trống) — audio đi qua giữ nguyên 100%, độ trễ 0.

> **Mẹo dùng với FL Studio:** Khi muốn kéo file từ ILLUKEY ra Playlist, đảm bảo cửa sổ Playlist đang mở và không bị che hoàn toàn. Giữ chuột trên dòng file trong "TÚI ĐỒ" và kéo sang Playlist hoặc Browser của FL Studio.

---

## 3. Tự build từ mã nguồn

### Yêu cầu
- CMake ≥ 3.22, C++17 (Xcode Command Line Tools trên macOS / Visual Studio 2022 trên Windows)
- Python 3.12 (cho engine)

### Build plugin C++ (JUCE)
```bash
cmake -B build/cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/cmake -j
```
Sản phẩm nằm trong `build/cmake/ILLUKEY_artefacts/Release/VST3/` (và `AU/` trên macOS).

### Đóng gói engine Python
- **macOS:**
  ```bash
  PYTHON=python3.12 scripts/build_engine_mac.sh
  ```
- **Windows (PowerShell):**
  ```powershell
  .\scripts\build_engine_win.ps1
  ```
Sau đó chép `dist/engine` vào thư mục dữ liệu của plugin (`%APPDATA%\ILLUKEY\engine` hoặc `~/Library/Application Support/ILLUKEY/engine`).

### Kiểm tra bằng `pluginval`
```bash
pluginval --strictness-level 5 --validate-in-process "build/cmake/ILLUKEY_artefacts/Release/VST3/ILLUKEY.vst3"
```

---

## 4. Kiến trúc & Lộ trình Giai đoạn 2

- **Giai đoạn 1 (hiện tại):**
  - Plugin JUCE C++ nhẹ, pass-through 0 latency, không chạy việc nặng trên audio thread hoặc message thread.
  - Gọi `illukey-engine` (PyInstaller onedir) bằng `juce::ChildProcess` trên background thread riêng; giao tiếp JSON từng dòng qua stdout (log của thư viện Python được tách sang `engine.log`).
  - Thuật toán dò BPM (Beat This) và dò Key giữ nguyên 100% từ `analysis.py`.
- **Giai đoạn 2 (đề xuất sau khi Giai đoạn 1 ổn định):**
  - Xuất model Beat This (`final0.ckpt`) sang ONNX và chạy bằng `onnxruntime` C++.
  - Port hàm `detect_key` (chỉ ~25 dòng NumPy FFT + chroma) sang C++ (`juce::dsp::FFT`).
  - Chỉ thay thế khi kiểm chứng kết quả BPM/Key khớp 100% với bản Python trên cùng bộ file thử. (Lưu ý: phần tải YouTube vẫn cần `yt-dlp + deno + ffmpeg` độc lập vì YouTube đổi chữ ký thường xuyên.)

---

## 5. Bản quyền & Giấy phép (lưu ý thương mại)

- Toàn bộ mascot, sprite, icon, giao diện pixel art trong repo này được tự thiết kế mới 100% — **không** dùng tài sản có bản quyền của bên thứ ba.
- Font nhúng: **Press Start 2P** và **VT323** (SIL Open Font License 1.1 — cho phép dùng thương mại, file `OFL-*.txt` nằm trong `assets/fonts/`).
- **Lưu ý quan trọng khi bán thương mại:**
  - **JUCE 8** yêu cầu giấy phép thương mại (hoặc GPLv3 nếu mở mã nguồn).
  - **FFmpeg** bản `gpl` trên Windows cần chú ý giấy phép GPL; khi bán thương mại nên dùng bản build **LGPL** (không `--enable-gpl`) hoặc để người dùng tải FFmpeg riêng.
  - **Beat This** (CP-JKU) phát hành theo MIT License; checkpoint `final0.ckpt` cần kiểm tra điều khoản nghiên cứu/thương mại của tác giả trước khi đóng gói bán.
