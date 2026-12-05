param([string]$Compiler = '.\out\nux.exe')
$ErrorActionPreference = 'Stop'
Set-Location $PSScriptRoot
if (!(Get-Command cl.exe -ErrorAction SilentlyContinue)) { . .\tools.ps1 }
function BuildCase($source, $accept) {
    $source | Set-Content out/type-case.nux -Encoding ascii
    $log = & $Compiler build out/type-case.nux out/type-case.exe 2>&1
    if (($LASTEXITCODE -eq 0) -ne $accept) { throw "Unexpected compile result: $source $log" }
}
BuildCase (Get-Content typed.nux -Raw) $true
$result = .\out\type-case.exe
if ($LASTEXITCODE -or ($result -join ',') -ne 'total=65530,true,255,false,18446744073709551615,A') { throw "Bad output: $result" }
foreach ($bad in @(
    'var x: u8 = 256;', 'var x: f32 = 0.1;', 'var x: float = 9007199254740993;',
    'var x: u16 = -1;',
    'var x = 1; x = true;',
    'if (1) { println(0); }',
    'var x = input(); var y: i16 = x;',
    'var x = 1.5; var y: int = x;',
    'var a: u64 = 2; var b = a + 1;',
    'var a = list(1); push(a, "text");',
    'var x = 18446744073709551616;',
    'var x: Unknown = 2;'
)) { BuildCase "func main(){ $bad }" $false }
BuildCase 'func bad(x: int) -> bool { return x; } func main(){}' $false
BuildCase 'func f(x: string){} func main(){ f(1); }' $false
BuildCase 'struct A {var x:int;}; struct B {var x:int;}; func main(){var a:A=B(1);}' $false
foreach ($bad in @(
    'var x: u8 = 255; println(x + x);',
    'var x = 256; println(as_byte(x));',
    'println(as_int(1.5));', 'println(char(55296));',
    'var x = 0; println(1 / x);'
)) {
    BuildCase "func main(){ $bad }" $true
    $log = .\out\type-case.exe 2>&1
    if ($LASTEXITCODE -ne 1) { throw "Expected runtime error: $bad $log" }
}
Write-Host 'Type tests passed.'

