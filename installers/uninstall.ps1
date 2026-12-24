# uninstall.ps1 — remove a Nux installation on Windows
#
# The work is done by install.ps1 -Uninstall, so there is one description of what "installed" means.

param([string]$Prefix = "$env:LOCALAPPDATA\Nux")

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
& (Join-Path $here 'install.ps1') -Prefix $Prefix -Uninstall
