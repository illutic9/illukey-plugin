; Bộ cài 1-click Windows 64-bit cho ILLUKEY by blf.illutic (Inno Setup 6)
; Build: iscc installer\windows\ILLUKEY.iss

#define MyAppName      "ILLUKEY"
#define MyAppVersion   "1.2.0"
#define MyAppPublisher "blf.illutic"
#define MyAppURL       "https://www.instagram.com/blf.illutic/"

[Setup]
AppId={{7B2E4C9A-3F81-4D2E-9C1A-8E5D4F1A2B3C}
AppName={#MyAppName} by {#MyAppPublisher}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
DefaultDirName={commonappdata}\ILLUKEY
DisableDirPage=yes
DisableProgramGroupPage=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no
OutputDir=..\..\dist
OutputBaseFilename=ILLUKEY-Windows-Setup
Compression=lzma2/fast
SolidCompression=no
WizardStyle=modern
UninstallDisplayName={#MyAppName} VST3 Plugin ({#MyAppPublisher})

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
; Plugin VST3 chuẩn hệ thống (FL Studio, Ableton, Reaper tự quét)
Source: "..\..\build\cmake\ILLUKEY_artefacts\Release\VST3\ILLUKEY.vst3\*"; DestDir: "{commoncf64}\VST3\ILLUKEY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs

; Engine CLI + Beat This AI + yt-dlp + ffmpeg + ffprobe + deno
Source: "..\..\dist\engine\*"; DestDir: "{commonappdata}\ILLUKEY\engine"; Flags: ignoreversion recursesubdirs createallsubdirs

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\ILLUKEY.vst3"
Type: filesandordirs; Name: "{commonappdata}\ILLUKEY\engine"

[Messages]
WelcomeLabel2=This will install [name/ver] (VST3 plugin + KeyBPM AI v2 engine + FFmpeg + Deno) on your computer.%n%nAfter installation, open FL Studio -> Options -> Manage plugins -> Find installed plugins, then load ILLUKEY onto any Mixer slot.
FinishedLabel=ILLUKEY has been installed!%n%nOpen your DAW (FL Studio / Ableton / Reaper), scan for new VST3 plugins, and add ILLUKEY to any Mixer track.
