# Đóng gói illukey-engine (PyInstaller onedir) cho Windows x64 với mô hình custom KeyBPM-Lab v2.
# Kết quả: dist\engine\ (illukey-engine.exe, _internal\, ffmpeg.exe, ffprobe.exe, deno.exe, checkpoints\)
$ErrorActionPreference = "Stop"
Set-Location (Join-Path $PSScriptRoot "..")

$Work = "build\engine"
$Bin  = Join-Path $Work "bin"
$Out  = "dist\engine"
New-Item -ItemType Directory -Force $Bin | Out-Null

# 1) Tải ffmpeg, ffprobe, deno
if (-not (Test-Path (Join-Path $Bin "ffmpeg.exe"))) {
    Invoke-WebRequest "https://github.com/BtbN/FFmpeg-Builds/releases/download/latest/ffmpeg-master-latest-win64-gpl.zip" -OutFile (Join-Path $Work "ffmpeg.zip")
    Expand-Archive (Join-Path $Work "ffmpeg.zip") -DestinationPath (Join-Path $Work "ffmpeg_tmp") -Force
    Copy-Item (Join-Path $Work "ffmpeg_tmp\*\bin\ffmpeg.exe")  $Bin -Force
    Copy-Item (Join-Path $Work "ffmpeg_tmp\*\bin\ffprobe.exe") $Bin -Force
}
if (-not (Test-Path (Join-Path $Bin "deno.exe"))) {
    Invoke-WebRequest "https://github.com/denoland/deno/releases/latest/download/deno-x86_64-pc-windows-msvc.zip" -OutFile (Join-Path $Work "deno.zip")
    Expand-Archive (Join-Path $Work "deno.zip") -DestinationPath $Bin -Force
}

# 2) PyInstaller onedir
python -m PyInstaller --noconfirm --clean --console --name illukey-engine `
    --distpath (Join-Path $Work "dist") --workpath (Join-Path $Work "pyi") --specpath $Work `
    --paths engine `
    --hidden-import analysis `
    --hidden-import keybpm.engine `
    --collect-all keybpm `
    --collect-all librosa `
    --collect-all lazy_loader `
    --collect-all yt_dlp --collect-all yt_dlp_ejs `
    --exclude-module essentia --exclude-module tensorboard `
    --exclude-module matplotlib --exclude-module tkinter --exclude-module PySide6 `
    engine\illukey_engine.py

if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null
Copy-Item (Join-Path $Work "dist\illukey-engine") $Out -Recurse
Copy-Item (Join-Path $Bin "ffmpeg.exe")  $Out
Copy-Item (Join-Path $Bin "ffprobe.exe") $Out
Copy-Item (Join-Path $Bin "deno.exe")    $Out
Copy-Item "engine\checkpoints" (Join-Path $Out "checkpoints") -Recurse

Write-Host "Engine OK: $Out"
& (Join-Path $Out "illukey-engine.exe") version
