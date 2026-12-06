; Windows installer (Inno Setup 6): iscc /DAppVersion=0.9.0-alpha tools\windows\redwing.iss  ->  Builds\Redwing-<version>-setup.exe
; Needs a finished build in Builds\ and ONNX Runtime in libs\onnxruntime (tools\fetch-onnxruntime.ps1 -NoModels).
#ifndef AppVersion
  #define AppVersion "0.9.0-alpha"
#endif

[Setup]
AppId={{69EB300C-AF8A-4016-B564-4F31895DF0F8}
AppName=Redwing
AppVersion={#AppVersion}
VersionInfoVersion=0.9.0.0
AppPublisher=DarkRooms
AppPublisherURL=https://github.com/igorbannicov/redwing
DefaultDirName={autopf}\Redwing
DefaultGroupName=Redwing
UninstallDisplayIcon={app}\Redwing.exe
SetupIconFile=..\..\Resources\icon.ico
LicenseFile=..\..\LICENSE
OutputDir=..\..\Builds
OutputBaseFilename=Redwing-{#AppVersion}-setup
Compression=lzma2
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern

[Files]
Source: "..\..\Builds\Redwing.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\libs\onnxruntime\lib\*.dll"; DestDir: "{app}"; Flags: ignoreversion
; Basic Pitch ships; the Demucs stem models are downloaded by the app (the licence of their weights is unclear)
Source: "..\..\Resources\models\*"; DestDir: "{app}\models"; Excludes: "htdemucs*.onnx"; Flags: ignoreversion recursesubdirs
Source: "..\..\Builds\VST3\*"; DestDir: "{commoncf64}\VST3\Redwing"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\..\THIRD-PARTY.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Redwing"; Filename: "{app}\Redwing.exe"
Name: "{autodesktop}\Redwing"; Filename: "{app}\Redwing.exe"; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop icon"; Flags: unchecked

[Run]
Filename: "{app}\Redwing.exe"; Description: "Start Redwing"; Flags: nowait postinstall skipifsilent
