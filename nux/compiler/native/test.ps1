$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
. .\tools.ps1
foreach ($bad in @(
    'func main(){ var a="x"; var b=a; }',
    'func change(&x){ x="y"; } func main(){ var a="x"; change(a); }',
    'func main(){ println("unfinished); }'
)) {
    $bad | Set-Content out/negative.nux -Encoding ascii
    .\out\nux.exe build out/negative.nux out/negative.exe
    if (!$LASTEXITCODE) { throw "Accepted invalid source: $bad" }
}
'func main(){ var a="x"; var b=move(a); println(a); }' | Set-Content out/negative.nux -Encoding ascii
.\out\nux.exe build out/negative.nux out/negative.exe
if ($LASTEXITCODE) { throw 'Move test failed to compile' }
.\out\negative.exe
if ($LASTEXITCODE -ne 1) { throw 'Moved value was readable' }
Write-Host 'Negative tests passed.'
