param([string]$Compiler = '.\out\nux.exe')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    & $Compiler build kernel.nux out/kernel.exe
    if ($LASTEXITCODE) { throw 'Nux build failed' }
    . .\tools.ps1
    $llvm = if ($env:NUX_LLVM_BIN) { $env:NUX_LLVM_BIN } else { "$env:ProgramFiles\LLVM\bin" }
    @"
#include <stdio.h>
#include <stdint.h>
int main(void) {
    uint32_t x = 1;
    for (int i=0; i<50000000; ++i) {
        x *= 1664525u;
        x = (x<<7) | (x>>25);
        x += 1013904223u;
    }
    printf("%u\n", (unsigned)x);
}
"@ | Set-Content out/reference.c -Encoding ascii
    & "$llvm\clang.exe" -O3 out/reference.c -o out/reference.exe
    if ($LASTEXITCODE) { throw 'Reference build failed' }
    $samples = @{kernel=@();reference=@()}
    for ($i=0; $i -lt 12; $i++) {
        $order = if ($i % 2) { 'reference','kernel' } else { 'kernel','reference' }
        foreach ($name in $order) {
            $timer = [Diagnostics.Stopwatch]::StartNew()
            $result = & ".\out\$name.exe"
            $timer.Stop()
            if ($LASTEXITCODE -or $result -ne '3552244205') { throw "wrong result $name" }
            if ($i) { $samples[$name] += $timer.Elapsed.TotalMilliseconds }
        }
    }
    foreach ($name in 'kernel','reference') {
        $median = ($samples[$name] | Sort-Object)[5]
        Write-Host "$name median $median ms (11 runs including startup)"
        & "$llvm\llvm-objdump.exe" -d "out/$name.exe" | Set-Content "out/$name.dis"
        Select-String -Path "out/$name.dis" -Pattern '1664525|19660d' -Context 0,2 | Select-Object -First 1
    }
} finally { Pop-Location }
