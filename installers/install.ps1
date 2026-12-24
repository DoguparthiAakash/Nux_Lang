# install.ps1 — install Nux on Windows
#
#   .\install.ps1                     # into $env:LOCALAPPDATA\Nux
#   .\install.ps1 -Prefix C:\Nux      # somewhere else
#   .\install.ps1 -NoPath             # do not touch the user PATH
#   .\install.ps1 -Uninstall
#
# The same three rules as the POSIX installer, because they are properties of a good installer rather than of a shell:
# no administrator rights required, no silent edits to the environment, and everything recorded in a manifest so removal
# is exact.
#
# A note on execution policy: running this file may require
#   powershell -ExecutionPolicy Bypass -File .\install.ps1
# which is stated here rather than in a document nobody opens.

param(
    [string]$Prefix = "$env:LOCALAPPDATA\Nux",
    [switch]$NoPath,
    [switch]$Uninstall
)

$ErrorActionPreference = 'Stop'
$packageDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$manifest = Join-Path $Prefix 'MANIFEST'

function Write-Say($message) { Write-Host $message }
function Write-Die($message) { Write-Error $message; exit 1 }

if ($Uninstall) {
    if (-not (Test-Path $manifest)) { Write-Die "nothing installed at $Prefix (no MANIFEST)" }

    Write-Say "removing $Prefix"
    $entries = Get-Content $manifest | Sort-Object -Descending
    foreach ($entry in $entries) {
        if (Test-Path $entry) {
            if ((Get-Item $entry) -is [System.IO.DirectoryInfo]) {
                Remove-Item $entry -Recurse -Force -ErrorAction SilentlyContinue
            } else {
                Remove-Item $entry -Force -ErrorAction SilentlyContinue
            }
        }
    }
    Remove-Item $manifest -Force -ErrorAction SilentlyContinue

    if (-not $NoPath) {
        $userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
        if ($userPath -and $userPath.Contains((Join-Path $Prefix 'bin'))) {
            $cleaned = ($userPath -split ';' | Where-Object { $_ -and $_ -ne (Join-Path $Prefix 'bin') }) -join ';'
            [Environment]::SetEnvironmentVariable('Path', $cleaned, 'User')
            Write-Say "removed $Prefix\bin from the user PATH"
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

if ((Test-Path (Join-Path $packageDir 'bin')) -and (Get-ChildItem (Join-Path $packageDir 'bin') -ErrorAction SilentlyContinue)) {
    Copy-Tree (Join-Path $packageDir 'bin') (Join-Path $Prefix 'bin')
    Write-Say "  installed the compiler to $Prefix\bin"
} else {
    Write-Say '  this package has no compiler binary; sources only'
}

foreach ($dir in @('lib', 'share')) {
    if (Test-Path (Join-Path $packageDir $dir)) {
        Copy-Tree (Join-Path $packageDir $dir) (Join-Path $Prefix $dir)
        Write-Say "  installed $dir\"
    }
}

foreach ($file in @('VERSION', 'LICENSE', 'README.md')) {
    $source = Join-Path $packageDir $file
    if (Test-Path $source) {
        Copy-Item $source (Join-Path $Prefix $file) -Force
        Add-Content $manifest (Join-Path $Prefix $file)
    }
}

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
Write-Say '  nux --help'
Write-Say '  nux run examples\hello.nux'
