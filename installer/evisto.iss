; Inno Setup script of Evisto. Build: iscc installer\evisto.iss  (writes dist\Evisto-<version>-setup.exe)
; The folder bin\Release must hold a Release build of the Visual Studio solution. tools\release.ps1 builds it and passes
; /DAppVersion=<version of src\common\version.h>; the value below is used when iscc is run by hand. /DRuntimeDir=<folder of the
; Visual C++ runtime> adds its DLLs, which a new Windows does not have. /DWithGrammar adds the grammar engine (64 MB): without it, the
; default edition checks the spelling only.

#define AppName "Evisto"
#ifndef AppVersion
  #define AppVersion "2.8.0"
#endif
#define AppPublisher "Thomas Gourgnier"
#define AppURL "https://www.rebisway.com"

[Setup]
AppId={{4E8C2B71-93D5-4A6F-B0E2-5C7D1F9A3E64}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher={#AppPublisher}
AppPublisherURL={#AppURL}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
; same AppId as Rondo 1.0: the setup updates it in its own folder (the data folder is kept), with a new group in the start menu
UsePreviousGroup=no
UninstallDisplayIcon={app}\evisto.exe
LicenseFile=..\LICENSE
OutputDir=..\dist
#ifdef WithGrammar
OutputBaseFilename=Evisto-{#AppVersion}-grammar-setup
#else
OutputBaseFilename=Evisto-{#AppVersion}-setup
#endif
Compression=lzma2/ultra
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; per-user install by default: the preferences and the log go in the data folder beside the executable, which must be writable
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern
; the .evo files open with Evisto
ChangesAssociations=yes
SetupIconFile=..\icons\evisto.ico

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

; What Rondo 1.0 left under its former name
[InstallDelete]
Type: files; Name: "{app}\rondo.exe"
Type: files; Name: "{app}\icons\rondo*"
Type: files; Name: "{app}\samples\welcome\assets\rondo.png"
Type: files; Name: "{autodesktop}\Rondo.lnk"
Type: filesandordirs; Name: "{autoprograms}\Rondo"
#ifndef WithGrammar
; the grammar engine of an edition that had it
Type: filesandordirs; Name: "{app}\grammar-engine"
#endif

[Files]
Source: "..\bin\Release\evisto.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\third\tsf\LICENSE"; DestDir: "{app}"; DestName: "LICENSE-TinySoundFont.txt"; Flags: ignoreversion
Source: "..\third\miniaudio\LICENSE"; DestDir: "{app}"; DestName: "LICENSE-miniaudio.txt"; Flags: ignoreversion
Source: "..\third\JoltPhysics\LICENSE"; DestDir: "{app}"; DestName: "LICENSE-JoltPhysics.txt"; Flags: ignoreversion
Source: "..\third\glslang\LICENSE.txt"; DestDir: "{app}"; DestName: "LICENSE-glslang.txt"; Flags: ignoreversion
#ifdef RuntimeDir
Source: "{#RuntimeDir}\msvcp140.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RuntimeDir}\vcruntime140.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#RuntimeDir}\vcruntime140_1.dll"; DestDir: "{app}"; Flags: ignoreversion
#endif
Source: "..\bin\Release\dict\*"; DestDir: "{app}\dict"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\bin\Release\fonts\*"; DestDir: "{app}\fonts"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\bin\Release\icons\*"; DestDir: "{app}\icons"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\bin\Release\lang\*"; DestDir: "{app}\lang"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\samples\*"; DestDir: "{app}\samples"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\templates\*"; DestDir: "{app}\templates"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\applications\*"; DestDir: "{app}\applications"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\objects\*"; DestDir: "{app}\objects"; Flags: ignoreversion recursesubdirs createallsubdirs
#ifdef WithGrammar
Source: "..\bin\Release\grammar-engine\*"; DestDir: "{app}\grammar-engine"; Excludes: "__pycache__"; Flags: ignoreversion recursesubdirs createallsubdirs
#endif
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\evisto.exe"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\evisto.exe"; Tasks: desktopicon

[Registry]
Root: HKA; Subkey: "Software\Classes\.evo"; ValueType: string; ValueName: ""; ValueData: "Evisto.Presentation"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\.evo\OpenWithProgids"; ValueType: none; ValueName: "Evisto.Presentation"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\Evisto.Presentation"; ValueType: string; ValueName: ""; ValueData: "Evisto"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\Evisto.Presentation\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\evisto.exe,0"
Root: HKA; Subkey: "Software\Classes\Evisto.Presentation\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\evisto.exe"" ""%1"""

[Run]
Filename: "{app}\evisto.exe"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
