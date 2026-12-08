# Đóng gói illukey-engine (PyInstaller onedir) cho Windows x64.
# Kết quả: dist\engine\ (illukey-engine.exe, _internal\, ffmpeg.exe, ffprobe.exe, deno.exe, torch_home\)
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

# 2) Tải checkpoint Beat This để chạy offline
$CkptDir = Join-Path $Work "torch_home\hub\checkpoints"
New-Item -ItemType Directory -Force $CkptDir | Out-Null
$Ckpt = Join-Path $CkptDir "beat_this-final0.ckpt"
if (-not (Test-Path $Ckpt)) {
    try {
        Invoke-WebRequest "https://huggingface.co/oulianov/beat_this/resolve/main/final0.ckpt" -OutFile $Ckpt
    } catch {
        Invoke-WebRequest "https://cloud.cp.jku.at/public.php/dav/files/7ik4RrBKTS273gp/final0.ckpt" -OutFile $Ckpt
    }
}

# 3) PyInstaller onedir
python -m PyInstaller --noconfirm --clean --console --name illukey-engine `
    --distpath (Join-Path $Work "dist") --workpath (Join-Path $Work "pyi") --specpath $Work `
    --paths engine `
    --hidden-import analysis `
    --collect-all yt_dlp --collect-all yt_dlp_ejs `
    --collect-all beat_this --collect-all soxr --collect-all rotary_embedding_torch `
    --exclude-module essentia --exclude-module tensorboard `
    --exclude-module matplotlib --exclude-module tkinter --exclude-module PySide6 `
    engine\illukey_engine.py

if (Test-Path $Out) { Remove-Item $Out -Recurse -Force }
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null
Copy-Item (Join-Path $Work "dist\illukey-engine") $Out -Recurse
Copy-Item (Join-Path $Bin "ffmpeg.exe")  $Out
Copy-Item (Join-Path $Bin "ffprobe.exe") $Out
Copy-Item (Join-Path $Bin "deno.exe")    $Out
Copy-Item (Join-Path $Work "torch_home") $Out -Recurse

Write-Host "Engine OK: $Out"
& (Join-Path $Out "illukey-engine.exe") version
