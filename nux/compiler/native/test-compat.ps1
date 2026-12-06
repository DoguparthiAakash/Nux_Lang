param([string]$Sdk='out/preview-21')
$ErrorActionPreference='Stop'
$exe=(Resolve-Path "$Sdk/nux.exe").Path
$fixtures=Join-Path $PSScriptRoot 'fixtures/preview11'
foreach($file in Get-ChildItem "$PSScriptRoot/fixtures/preview*/*.nux"){
    $output=(& $exe run $file.FullName) -join [char]10
    if($LASTEXITCODE -or $output -cne ((Get-Content "$($file.FullName).txt") -join [char]10)){throw "Compatibility regression in $file"}
}
$tmp=Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
Copy-Item "$fixtures/project" $tmp -Recurse
Push-Location $tmp
try {
    $before=(Get-FileHash Bonfort.lock).Hash
    & $exe run
    if($LASTEXITCODE -or (Get-FileHash Bonfort.lock).Hash -ne $before){throw 'Old lock changed or failed'}
    $original=Get-Content Bonfort.lock -Raw
    $original.Replace('c54ac42','0000000') | Set-Content Bonfort.lock -Encoding ascii
    & $exe check
    if(!$LASTEXITCODE){throw 'Accepted unknown revision'}
    & $exe lock
    if($LASTEXITCODE -or (Get-Content Bonfort.lock -Raw).Contains('c54ac42')){throw 'Explicit upgrade failed'}
    & $exe +preview-9999 version
    if(!$LASTEXITCODE){throw 'Unexpected SDK fallback'}
} finally {
    Pop-Location
    Remove-Item -LiteralPath $tmp -Recurse -Force
}
Write-Host 'Classic source, output and locked project tests passed.'

$tmp=Join-Path ([IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
Copy-Item "$PSScriptRoot/fixtures/preview12/local" $tmp -Recurse
Push-Location "$tmp/app"
try {
    & $exe run
    if($LASTEXITCODE){throw 'Bundled library displaced local dependency'}
} finally {
    Pop-Location
    Remove-Item -LiteralPath $tmp -Recurse -Force
}
