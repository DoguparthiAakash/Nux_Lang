$ErrorActionPreference = 'Stop'
$current = Split-Path (Get-Command nux.exe).Source
$base = Split-Path $current
$previous = Join-Path $base 'previous-preview-18'
$parked = Join-Path $base 'inactive-preview-18'
$new = Join-Path $base 'preview-18'
if ((Split-Path $current -Leaf) -ne 'current' -or
    (Get-Item $current).LinkType -ne 'Junction' -or
    @((Get-Item $current).Target)[0] -ne $new -or
    (Get-Item $previous).LinkType -ne 'Junction' -or
    @((Get-Item $previous).Target)[0] -ne (Join-Path $base 'preview-17') -or
    (Test-Path $parked)) { throw 'Unexpected installation layout' }
foreach ($f in 'VERSION','nux.json') {
    if (!(Test-Path "$new/rollback/$f")) { throw "Missing backup $f" }
}
[IO.Directory]::Move($current,$parked)
try { [IO.Directory]::Move($previous,$current) }
catch { [IO.Directory]::Move($parked,$current); throw }
Copy-Item "$new/rollback/VERSION","$new/rollback/nux.json" $base -Force
& "$current/nux.exe" version
