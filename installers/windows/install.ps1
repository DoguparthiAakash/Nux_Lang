# install.ps1 — install Nux on Windows
#
# Run install.cmd rather than this file. Windows refuses an unsigned .ps1 by default, and the refusal reads like a warning
# about the package rather than a setting on the machine — so the package ships a .cmd that calls this script with
# -ExecutionPolicy Bypass for one process, which changes nothing on the machine and needs no administrator rights.
#
# If you are here deliberately:
#
#   powershell -ExecutionPolicy Bypass -File .\install.ps1
#   powershell -ExecutionPolicy Bypass -File .\install.ps1 -Prefix C:\Nux
#   powershell -ExecutionPolicy Bypass -File .\install.ps1 -NoPath
#   powershell -ExecutionPolicy Bypass -File .\install.ps1 -Uninstall
#
# A file downloaded through a browser also carries a zone marker. If Windows still refuses, remove it:
#
#   Unblock-File .\install.ps1
#
# The same four rules as the POSIX installers, because they are properties of a good installer rather than of a shell: no
# administrator rights, no silent environment edits, idempotent, and reversible through a manifest.

param(
    [string]$Prefix = "$env:LOCALAPPDATA\Nux",
    [switch]$NoPath,
    [switch]$Uninstall
)

$ErrorActionPreference = 'Stop'
$packageDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$manifest = Join-Path $Prefix 'MANIFEST'

function Write-Say($m) { Write-Host $m }
function Write-Die($m) { Write-Error $m; exit 1 }

if ($Uninstall) {
    if (-not (Test-Path $manifest)) { Write-Die "nothing installed at $Prefix (no MANIFEST)" }

    Get-Content $manifest | Sort-Object -Descending | ForEach-Object {
        if (Test-Path $_) {
            if ((Get-Item $_) -is [System.IO.DirectoryInfo]) {
                Remove-Item $_ -Recurse -Force -ErrorAction SilentlyContinue
            } else {
                Remove-Item $_ -Force -ErrorAction SilentlyContinue
            }
        }
    }
    Remove-Item $manifest -Force -ErrorAction SilentlyContinue

    if (-not $NoPath) {
        $binDir = Join-Path $Prefix 'bin'
        $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
        if ($userPath -and $userPath.Contains($binDir)) {
            $cleaned = ($userPath -split ';' | Where-Object { $_ -and $_ -ne $binDir }) -join ';'
            [Environment]::SetEnvironmentVariable('Path', $cleaned, 'User')
            Write-Say "removed $binDir from the user PATH"
        }
    }

    Write-Say 'removed.'
    exit 0
}

if (-not (Test-Path (Join-Path $packageDir 'VERSION'))) { Write-Die 'this does not look like a Nux package (no VERSION file)' }
$version = (Select-String -Path (Join-Path $packageDir 'VERSION') -Pattern '^version = (.*)$').Matches.Groups[1].Value

Write-Say "installing nux $version into $Prefix"
New-Item -ItemType Directory -Force -Path $Prefix | Out-Null
Set-Content -Path $manifest -Value '' -NoNewline

function Copy-Tree($source, $target) {
    if (-not (Test-Path $source)) { return }
    New-Item -ItemType Directory -Force -Path $target | Out-Null
    Add-Content $manifest $target

    Get-ChildItem $source -Recurse -Force | ForEach-Object {
        $relative = $_.FullName.Substring($source.Length).TrimStart('\')
        $destination = Join-Path $target $relative
        if ($_.PSIsContainer) {
            New-Item -ItemType Directory -Force -Path $destination | Out-Null
            Add-Content $manifest $destination
        } else {
            Copy-Item $_.FullName $destination -Force
            Add-Content $manifest $destination
        }
    }
}

foreach ($dir in @('bin', 'lib', 'share')) {
    if (Test-Path (Join-Path $packageDir $dir)) { Copy-Tree (Join-Path $packageDir $dir) (Join-Path $Prefix $dir) }
}

foreach ($file in @('VERSION', 'LICENSE', 'README.md')) {
    $source = Join-Path $packageDir $file
    if (Test-Path $source) {
        Copy-Item $source (Join-Path $Prefix $file) -Force
        Add-Content $manifest (Join-Path $Prefix $file)
    }
}

$launcher = Join-Path $Prefix 'bin\nux.exe'
if (Test-Path $launcher) { Write-Say '  the launcher is installed' }

if (-not $NoPath) {
    $binDir = Join-Path $Prefix 'bin'
    $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    if ($userPath -and $userPath.Contains($binDir)) {
        Write-Say '  PATH already configured'
    } else {
        $updated = if ($userPath) { "$userPath;$binDir" } else { $binDir }
        [Environment]::SetEnvironmentVariable('Path', $updated, 'User')
        Write-Say "  added $binDir to the user PATH"
        Write-Say '  open a new terminal for it to take effect'
    }
}

Write-Say ''
Write-Say 'installed. Next:'
Write-Say '  nux.exe'
Write-Say '  nux self build'
