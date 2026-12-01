#ifndef AppVersion
  #define AppVersion "1.0b"
#endif

#ifndef SourceDir
  #define SourceDir "."
#endif

#ifndef OutputDir
  #define OutputDir "."
#endif

[Setup]
AppId={{AB03E6E9-679C-4D81-A93B-7E935239E572}
AppName=Gemfall 2
AppVersion={#AppVersion}
AppPublisher=Gemfall 2
DefaultDirName={autopf}\Gemfall 2
DefaultGroupName=Gemfall 2
UninstallDisplayIcon={app}\bin\gemfall2.exe
OutputDir={#OutputDir}
OutputBaseFilename=gemfall2-{#AppVersion}-windows-ucrt64-setup
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; \
    GroupDescription: "Additional icons:"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; \
    Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Gemfall 2"; Filename: "{app}\bin\gemfall2.exe"; \
    WorkingDir: "{app}"
Name: "{autodesktop}\Gemfall 2"; Filename: "{app}\bin\gemfall2.exe"; \
    WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\bin\gemfall2.exe"; Description: "Launch Gemfall 2"; \
    Flags: postinstall nowait skipifsilent
