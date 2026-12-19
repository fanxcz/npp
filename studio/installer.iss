; N++ Studio standalone Windows installer
#define AppName "N++ Studio"
[Setup]
AppId={{8F0798F6-B075-4401-8C46-D80D12CC137E}
AppName={#AppName}
AppVersion=4.0.0-dev.2
AppPublisher=fanxcz
AppPublisherURL=https://github.com/fanxcz/npp
DefaultDirName={localappdata}\Programs\NppStudio
DefaultGroupName=N++ Studio
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=NppStudio-Setup-Windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayIcon={app}\Studio.exe
SetupLogging=yes
[Files]
Source: "..\package\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{autoprograms}\N++ Studio"; Filename: "{app}\Studio.exe"; WorkingDir: "{app}"
[Run]
Filename: "{app}\Studio.exe"; Description: "Launch N++ Studio"; Flags: nowait postinstall skipifsilent
