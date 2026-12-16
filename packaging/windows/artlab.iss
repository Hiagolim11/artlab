; ArtLab installer (Inno Setup 6).
; Built by packaging/windows/make-packages.ps1:
;   iscc /DAppVersion=<version> /DSourceDir=<installed folder> /O<output folder> artlab.iss

#ifndef AppVersion
  #error Pass /DAppVersion=<version>
#endif
#ifndef SourceDir
  #error Pass /DSourceDir=<folder with artlab.exe>
#endif

[Setup]
AppId={{8F4C2B1E-7A3D-4E59-9C1B-2D6A5E8F0B37}
AppName=ArtLab
AppVersion={#AppVersion}
AppVerName=ArtLab {#AppVersion}
AppPublisher=ArtLab
DefaultDirName={autopf}\ArtLab
DefaultGroupName=ArtLab
DisableProgramGroupPage=yes
; Per user by default (no admin); the dialog lets the user install for everyone.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=ArtLab-{#AppVersion}-setup-x64
SetupIconFile=..\..\resources\app\artlab.ico
UninstallDisplayIcon={app}\artlab.exe
UninstallDisplayName=ArtLab
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ChangesAssociations=yes

[Languages]
Name: "brazilianportuguese"; MessagesFile: "compiler:Languages\BrazilianPortuguese.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\ArtLab"; Filename: "{app}\artlab.exe"
Name: "{autodesktop}\ArtLab"; Filename: "{app}\artlab.exe"; Tasks: desktopicon

[Registry]
; .pxa opens in ArtLab ("Projeto do ArtLab").
Root: HKA; Subkey: "Software\Classes\.pxa"; ValueType: string; ValueName: ""; ValueData: "ArtLab.Projeto"; Flags: uninsdeletevalue
Root: HKA; Subkey: "Software\Classes\ArtLab.Projeto"; ValueType: string; ValueName: ""; ValueData: "Projeto do ArtLab"; Flags: uninsdeletekey
Root: HKA; Subkey: "Software\Classes\ArtLab.Projeto\DefaultIcon"; ValueType: string; ValueName: ""; ValueData: "{app}\artlab.exe,0"
Root: HKA; Subkey: "Software\Classes\ArtLab.Projeto\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\artlab.exe"" ""%1"""

[Run]
Filename: "{app}\artlab.exe"; Description: "{cm:LaunchProgram,ArtLab}"; Flags: nowait postinstall skipifsilent
