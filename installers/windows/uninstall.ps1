# uninstall.ps1 — remove a Nux installation on Windows
param([string]$Prefix = "$env:LOCALAPPDATA\Nux")
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& (Join-Path $here 'install.ps1') -Prefix $Prefix -Uninstall
