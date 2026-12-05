$ErrorActionPreference = 'Stop'
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) {
    . "$PSScriptRoot/tools.ps1"
}
& "$PSScriptRoot/out/nux.exe" @args
exit $LASTEXITCODE
