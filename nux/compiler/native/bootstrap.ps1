$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
New-Item -Force -ItemType Directory out | Out-Null
$source = Get-Content compiler.nux -Raw
$shim = 'func readbyte(){return input();} func emit(c){print("~");print(c);print("~");}'
($shim + "`n" + $source + "`n" + 'println("BEGIN_NUX"); var result = translate(); print("END_NUX"); println(result);') | Set-Content out/seed.nux -Encoding ascii
$bytes = [Text.Encoding]::ASCII.GetBytes($source)
$sdk = (Get-Command nux.exe).Source
$prefix = @()
if ((& $sdk version) -match "native preview") { $prefix = @("sdk") }
$log = (@($bytes) + @(0) | %{[string]$_} | & $sdk @prefix run out/seed.nux) -join "`n"
if ($LASTEXITCODE -or $log -notmatch '(?s)BEGIN_NUX\s*(.*?)END_NUX0') { throw "Bootstrap failed: $log" }
$code = [regex]::Replace($Matches[1], '~(\d+)~', {param($m) [string][char][int]$m.Groups[1].Value})
[IO.File]::WriteAllText("$PSScriptRoot/out/seed.cpp",("#define NUX_COMPILER`n#include `"runtime.hpp`"`n" + $code + "`n#include `"driver.hpp`"`n"))

$env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
. .\tools.ps1
if (Get-Command cargo,rustc,nux.exe -ErrorAction SilentlyContinue) { throw 'Unexpected bootstrap tool on PATH' }
cl /nologo /std:c++20 /EHsc /O2 /MT /DNUX_BOOTSTRAP_FRONTEND /I. out/seed.cpp /Foout/seed.obj /Feout/seed.exe
if ($LASTEXITCODE) { throw 'Seed build failed' }
.\out\seed.exe library frontend.nux out/frontend.dll --tiny
if ($LASTEXITCODE) { throw 'Front-end bootstrap failed' }
.\out\seed.exe self-build out/stage2.exe
if ($LASTEXITCODE) { throw 'Stage 2 failed' }
.\out\stage2.exe self-build out/stage3.exe
if ($LASTEXITCODE) { throw 'Stage 3 failed' }
foreach ($stage in 'stage2','stage3') {
    $file = "out/$stage.cpp"
    if (Test-Path $file) { Remove-Item $file }
    & ".\out\$stage.exe" emit-compiler $file
    if ($LASTEXITCODE) { throw 'Translation failed' }
}
if ((Get-FileHash out/stage2.cpp).Hash -ne (Get-FileHash out/stage3.cpp).Hash) { throw 'Compiler output differs' }
.\out\stage3.exe build example.nux out/example.exe
if ($LASTEXITCODE) { throw 'Sample build failed' }
$result = .\out\example.exe
if ($LASTEXITCODE -or $result -ne '5050') { throw 'Incorrect sample result' }
.\out\stage3.exe build ownership.nux out/ownership.exe
if ($LASTEXITCODE) { throw 'Ownership build failed' }
$result = .\out\ownership.exe
if ($LASTEXITCODE -or $result -ne 'Nux!') { throw 'Ownership sample failed' }
.\out\stage3.exe verify-frontend
if ($LASTEXITCODE) { throw 'Front-end verification failed' }
Copy-Item out/stage3.exe out/nux.exe -Force
Write-Host 'Verified self-build and sample without Rust, Cargo or installed SDK.'
