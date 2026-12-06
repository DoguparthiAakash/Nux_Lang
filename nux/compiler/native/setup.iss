[Setup]
AppId=Nux.Portable.Preview21
AppName=Nux SDK Preview 21
AppVersion=21.0
DefaultDirName={localappdata}\Programs\Nux\preview-21
DefaultGroupName=Nux Preview 21
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
OutputDir=out
OutputBaseFilename=Nux-21-Setup-x64
Compression=lzma2/fast
SolidCompression=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\nux.exe
[Files]
Source: "out\preview-21\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\Nux Terminal"; Filename: "{cmd}"; Parameters: "/D /K set ""PATH=%CD%;%PATH%"""; WorkingDir: "{app}"
Name: "{group}\Nux Guide"; Filename: "{sys}\notepad.exe"; Parameters: """{app}\START.md"""


Name: "{group}\Nux Play"; Filename: "{app}\nux.exe"; Parameters: "play"; WorkingDir: "{userdocs}"
Name: "{group}\Nux Documentation"; Filename: "{app}\nux.exe"; Parameters: "docs"; WorkingDir: "{app}"
