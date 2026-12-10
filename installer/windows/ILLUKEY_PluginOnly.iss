; Gói cập nhật siêu nhẹ (~4 MB) chỉ chứa riêng ILLUKEY.vst3 (giữ nguyên toàn bộ Engine AI & file cũ)
#define MyAppName      "ILLUKEY"
#define MyAppVersion   "1.2.0"
#define MyAppPublisher "blf.illutic"
#define MyAppURL       "https://www.instagram.com/blf.illutic/"

[Setup]
AppId={{7B2E4C9A-3F81-4D2E-9C1A-8E5D4F1A2B3C}
AppName={#MyAppName} Plugin Update
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
DefaultDirName={commonappdata}\ILLUKEY
DisableDirPage=yes
DisableProgramGroupPage=yes
CreateUninstallRegKey=no
Uninstallable=no
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
CloseApplications=yes
RestartApplications=no
OutputDir=..\..\dist
OutputBaseFilename=ILLUKEY-Windows-Plugin-Only
Compression=lzma2/fast
SolidCompression=no
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Files]
Source: "..\..\build\cmake\ILLUKEY_artefacts\Release\VST3\ILLUKEY.vst3\*"; DestDir: "{commoncf64}\VST3\ILLUKEY.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
