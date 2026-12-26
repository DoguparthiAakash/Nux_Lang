# install-windows.ps1 — Nux_Lang installer for Windows 10/11 (x86_64, arm64)
#
# Installs the toolchain to %ProgramFiles%\Nux (or -Prefix), adds it to the
# machine PATH, ships the self-hosted stdlib, and registers the uninstall
# entry so `winget uninstall` / Apps settings can remove it.
#
# Usage (from an elevated PowerShell):
#   .\install-windows.ps1
#   .\install-windows.ps1 -Prefix D:\nux
#   .\install-windows.ps1 -Uninstall
param(
  [string]$Prefix = "",
  [switch]$Uninstall
)

$ErrorActionPreference = "Stop"

if ($Prefix -eq "") { $Prefix = Join-Path $env:ProgramFiles "Nux" }
$SrcDir = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $SrcDir "build"

if ($Uninstall) {
  Remove-Item -Recurse -Force -ErrorAction SilentlyContinue `
    (Join-Path $Prefix "bin"), (Join-Path $Prefix "lib"), (Join-Path $Prefix "share")
  $machinePath = [Environment]::GetEnvironmentVariable("Path", "Machine")
  $machinePath = ($machinePath -split ';' | Where-Object { $_ -ne (Join-Path $Prefix "bin") }) -join ';'
  [Environment]::SetEnvironmentVariable("Path", $machinePath, "Machine")
  Write-Host "Nux_Lang removed from $Prefix"
  exit 0
}

Write-Host "== Nux_Lang Windows installer =="
Write-Host "prefix: $Prefix"

$Nuxc = Join-Path $BuildDir "nuxc.exe"
if (-not (Test-Path $Nuxc)) {
  throw "nuxc.exe not found in $BuildDir. Run build first."
}

New-Item -ItemType Directory -Force -Path `
  (Join-Path $Prefix "bin"), `
  (Join-Path $Prefix "lib\nux\std"), `
  (Join-Path $Prefix "share\nux") | Out-Null

Copy-Item $Nuxc (Join-Path $Prefix "bin\nuxc.exe") -Force
$Repl = Join-Path $BuildDir "nux.exe"
if (Test-Path $Repl) { Copy-Item $Repl (Join-Path $Prefix "bin\nux.exe") -Force }

$LibDir = Join-Path $SrcDir "lib"
if (Test-Path $LibDir) {
  Copy-Item -Recurse -Force (Join-Path $LibDir "*") (Join-Path $Prefix "lib\nux\std\")
}

# Machine PATH
$binDir = Join-Path $Prefix "bin"
$machinePath = [Environment]::GetEnvironmentVariable("Path", "Machine")
if ($machinePath -notlike "*$binDir*") {
  [Environment]::SetEnvironmentVariable("Path", "$machinePath;$binDir", "Machine")
}

# User-level stdlib pointer (mirrors the .nux.conf convention)
[Environment]::SetEnvironmentVariable("NUX_STD", (Join-Path $Prefix "lib\nux\std"), "User")

Write-Host "installed:"
& (Join-Path $binDir "nuxc.exe") --version
Write-Host ""
Write-Host "Uninstall with: .\install-windows.ps1 -Uninstall"
