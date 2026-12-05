$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    foreach ($flags in @('', '--tiny')) {
        $opts = @()
        if ($flags) { $opts += $flags }
        $result = .\nux-next.cmd run libraries.nux @opts
        if ($LASTEXITCODE -or $result -ne 'Library and fault tests passed') { throw "library failure $flags" }
    }
    foreach ($invalid in @(
        'func main(){ var b=buffer(); }',
        'func main(){ var a="a"+"b"; }',
        'func main(){ var c=clone("x"); }',
        'use missing; func main(){}',
        'use math; func math_gcd(){} func main(){}',
        'func main(){ println(device_read(0)); }',
        'func main(){ assert(1); }'
    )) {
        $invalid | Set-Content out/library-case.nux -Encoding ascii
        .\nux-next.cmd build out/library-case.nux out/library-case.exe --tiny
        if (!$LASTEXITCODE) { throw "unexpected acceptance: $invalid" }
    }
    foreach ($body in @('assert(false);','println(shl(as_byte(1),8));','println(ai_dense4(Ai4(1,2,3,4),Ai4(0,0,0,0),0,0));')) {
        "use ai; func main(){ $body }" | Set-Content out/library-case.nux -Encoding ascii
        .\nux-next.cmd build out/library-case.nux out/library-case.exe --tiny
        if ($LASTEXITCODE) { throw "compile failure: $body" }
        .\out\library-case.exe
        if ($LASTEXITCODE -ne 1) { throw "missing runtime failure: $body" }
    }
    Write-Host 'Library and tiny profile tests passed.'
} finally { Pop-Location }
