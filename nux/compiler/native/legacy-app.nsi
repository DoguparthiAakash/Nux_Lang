Unicode true
RequestExecutionLevel user
Name "Nux Legacy Console Test"
OutFile "out\Nux-21-Legacy-Test-Setup-x86.exe"
InstallDir "$LOCALAPPDATA\NuxLegacyTest"
Page directory
Page instfiles
UninstPage uninstConfirm
UninstPage instfiles
Section
  SetOutPath "$INSTDIR"
  File /oname=NuxTest.exe "out\Nux-Test-x86.exe"
  WriteUninstaller "$INSTDIR\UninstallNuxTest.exe"
  DetailPrint "Run NuxTest.exe in a command prompt. Expected output: Tuesday"
SectionEnd
Section "Uninstall"
  Delete "$INSTDIR\NuxTest.exe"
  Delete "$INSTDIR\UninstallNuxTest.exe"
  RMDir "$INSTDIR"
SectionEnd
