[Setup]
AppId=Nux.Portable.Preview18
AppName=Nux SDK Preview 18
AppVersion=18.0
DefaultDirName={localappdata}\Programs\Nux\preview-18
DefaultGroupName=Nux Preview 18
PrivilegesRequired=lowest
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
OutputDir=out
OutputBaseFilename=Nux-18-Setup-x64
Compression=lzma2/fast
SolidCompression=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\nux.exe
[Files]
Source: "out\preview-18\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\Nux Terminal"; Filename: "{cmd}"; Parameters: "/D /K set ""PATH=%CD%;%PATH%"""; WorkingDir: "{app}"
Name: "{group}\Nux Guide"; Filename: "{sys}\notepad.exe"; Parameters: """{app}\START.md"""


Name: "{group}\Nux Play"; Filename: "{app}\nux.exe"; Parameters: "play"; WorkingDir: "{userdocs}"
