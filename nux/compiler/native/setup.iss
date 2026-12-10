[Setup]
SetupIconFile=docs\binary_icon.ico
AppId=Nux.Portable.Preview26
AppName=Nux SDK Preview 26
AppVersion=26.0
DefaultDirName={localappdata}\Programs\Nux\preview-26
DefaultGroupName=Nux Preview 26
PrivilegesRequired=lowest
ChangesEnvironment=yes
ArchitecturesAllowed=x64os
ArchitecturesInstallIn64BitMode=x64os
MinVersion=10.0
OutputDir=out
OutputBaseFilename=Nux-26-Setup-x64
Compression=lzma2/fast
SolidCompression=yes
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\nux.exe
[Files]
Source: "out\preview-26\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs
[Icons]
Name: "{group}\Nux Terminal"; Filename: "{cmd}"; Parameters: "/D /K set ""PATH=%CD%;%PATH%"""; WorkingDir: "{app}"
Name: "{group}\Nux Guide"; Filename: "{sys}\notepad.exe"; Parameters: """{app}\START.md"""


Name: "{group}\Nux Play"; Filename: "{app}\nux.exe"; Parameters: "play"; WorkingDir: "{userdocs}"
Name: "{group}\Nux Documentation"; Filename: "{app}\nux.exe"; Parameters: "docs"; WorkingDir: "{app}"
Name: "{group}\Facet - Nux 3D Demo"; Filename: "{app}\nuxe.exe"; Parameters: """{app}\examples\facet\target\facet.nuxe"""; WorkingDir: "{app}"

[Code]
function RegGetValueType(Key: Integer; SubKey, Name: String; Flags: Cardinal;
  var Kind: Cardinal; Data, Size: Integer): Integer;
  external 'RegGetValueW@advapi32.dll stdcall';

function SameFolder(Entry, Folder: String): Boolean;
begin
  Entry := Trim(Entry);
  if (Length(Entry) >= 2) and (Entry[1] = '"') and (Entry[Length(Entry)] = '"') then
    Entry := Copy(Entry, 2, Length(Entry)-2);
  Result := CompareText(RemoveBackslashUnlessRoot(Entry), Folder) = 0;
end;

function FindFolder(Value, Folder: String; var First, Last: Integer): Boolean;
begin
  First := 1;
  while First <= Length(Value) do begin
    Last := First;
    while (Last <= Length(Value)) and (Value[Last] <> ';') do Last := Last+1;
    if SameFolder(Copy(Value, First, Last-First), Folder) then begin
      Result := True;
      exit;
    end;
    First := Last+1;
  end;
  Result := False;
end;

procedure UpdatePath(Installing: Boolean);
var
  Value, Folder, Owned: String;
  First, Last: Integer;
  Kind: Cardinal;
  Written: Boolean;
begin
  Folder := RemoveBackslashUnlessRoot(ExpandConstant('{app}'));
  if not Installing then begin
    if not RegQueryStringValue(HKCU, 'Software\Nux\PathEntries', Folder, Owned) then exit;
  end;
  Kind := 2;
  if RegValueExists(HKCU, 'Environment', 'Path') then begin
    if RegGetValueType(HKCU, 'Environment', 'Path', $10000006, Kind, 0, 0) <> 0 then
      RaiseException('Cannot read the user PATH registry type.');
    if not RegQueryStringValue(HKCU, 'Environment', 'Path', Value) then
      RaiseException('Cannot read the user PATH.');
  end;
  if Installing then begin
    if FindFolder(Value, Folder, First, Last) then exit;
    if Value <> '' then Value := Folder+';'+Value else Value := Folder;
  end else begin
    if not FindFolder(Value, Folder, First, Last) then begin
      RegDeleteValue(HKCU, 'Software\Nux\PathEntries', Folder);
      exit;
    end;
    if Last <= Length(Value) then Last := Last+1
    else if First > 1 then First := First-1;
    Delete(Value, First, Last-First);
  end;
  if Kind = 1 then Written := RegWriteStringValue(HKCU, 'Environment', 'Path', Value)
  else Written := RegWriteExpandStringValue(HKCU, 'Environment', 'Path', Value);
  if not Written then RaiseException('Cannot save the user PATH.');
  if Installing then RegWriteStringValue(HKCU, 'Software\Nux\PathEntries', Folder, '1')
  else RegDeleteValue(HKCU, 'Software\Nux\PathEntries', Folder);
end;

procedure CurStepChanged(Step: TSetupStep);
begin
  if Step = ssPostInstall then UpdatePath(True);
end;

procedure CurUninstallStepChanged(Step: TUninstallStep);
begin
  if Step = usUninstall then UpdatePath(False);
end;
