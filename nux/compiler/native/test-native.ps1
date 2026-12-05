# Run from an ordinary Windows PowerShell session.
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
$oldPath = $env:Path
try {
    $env:Path = "$env:SystemRoot\System32;$env:SystemRoot"
    function Nux {
        & .\nux-next.cmd @args
        if ($LASTEXITCODE) { throw "Nux failed: $args" }
    }
    if ((Nux run typed.nux) -join ',' -ne 'total=65530,true,255,false,18446744073709551615,A') { throw 'typed output' }
    if ((Nux run example.nux) -ne '5050') { throw 'loop output' }
    if ((Nux run ownership.nux) -ne 'Nux!') { throw 'ownership output' }
    foreach ($pair in @{'windows-x64'=0x8664;'windows-arm64'=0xaa64}.GetEnumerator()) {
        $file = "out/$($pair.Key).exe"
        Nux build typed.nux $file --target $pair.Key
        $b = [IO.File]::ReadAllBytes((Resolve-Path $file))
        $pe = [BitConverter]::ToInt32($b,60)
        if ([BitConverter]::ToUInt32($b,$pe) -ne 0x4550 -or
            [BitConverter]::ToUInt16($b,$pe+4) -ne $pair.Value) { throw "Invalid PE $file" }
    }
    foreach ($pair in @{'aarch64-none'=183;'riscv64-none'=243;'x86_64-none'=62;'cortex-m4'=40}.GetEnumerator()) {
        $file = "out/$($pair.Key).o"
        Nux object typed.nux $file --target $pair.Key
        $b = [IO.File]::ReadAllBytes((Resolve-Path $file))
        if ([BitConverter]::ToUInt32($b,0) -ne 0x464c457f -or
            [BitConverter]::ToUInt16($b,18) -ne $pair.Value) { throw "Invalid ELF $file" }
    }
    'func main(){var b=buffer(); var i=0; while(i<100){push(b,as_byte(i));i=i+1;} println(value_or(at(b,99),0)); println(false && (1/0==0));}' |
        Set-Content 'out/byte test.nux' -Encoding ascii
    if ((Nux run 'out/byte test.nux') -join ',' -ne '99,false') { throw 'buffer growth or short circuit' }
    Write-Host 'Native execution and six target headers verified.'
} finally {
    $env:Path = $oldPath
    Pop-Location
}
