param([string]$Compiler = '.\out\nux.exe')
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    function CheckProgram($text, $mode) {
        $text | Set-Content out/array-case.nux -Encoding ascii
        & $Compiler build out/array-case.nux out/array-case.exe --tiny
        if ($mode -eq 'reject') {
            if (!$LASTEXITCODE) { throw "unexpected acceptance: $text" }
            return
        }
        if ($LASTEXITCODE) { throw "build failed: $text" }
        .\out\array-case.exe
        if ($LASTEXITCODE -ne $mode) { throw "unexpected status: $text" }
    }
    CheckProgram @"
use stats;
use binary;
type Packet = [byte; 4];
type Score = i16;
func make() -> Packet { return [1,2,3,4]; }
func last(p: Packet) -> byte { return p[3]; }
func main(){
    var packet = make();
    assert(last([1,2,3,4]) == 4);
    assert(unpack_le32(packet) == 0x04030201);
    var scores: [Score; 3] = [-1,4,3];
    assert(stats_min(scores) == -1 && stats_max(scores) == 4);
    var letters: [byte; 5] = [104,101,108,108,111];
    assert(fnv1a32(letters) == 0x4f9f2cab);
    var copy = scores;
    copy[0] *= 2;
    assert(scores[0] == -1);
    var sum = 0;
    for x in scores { sum += x; scores[2] = 0; }
    for i in 5..3 { assert(false); }
    assert(sum == 6);
    var u: u8 = 255;
    assert(wrapping_add(u,1)==0 && saturating_add(u,1)==255);
    assert(saturating_sub(as_i8(-127),2)==-128);
    assert(wrapping_sub(as_byte(0),1)==255);
    assert(rotate_left(as_byte(128),9)==1 && rotate_right(as_byte(1),1)==128);
    assert(leading_zeros(as_u16(0))==16 && trailing_zeros(as_byte(8))==3);
    assert(swap_bytes(as_u16(0xabcd))==0xcdab);
    assert(sqrt(9.0)==3.0 && abs(-3.5)==3.5);
    assert(abs(-4)==4 && clamp(11,1,9)==9);
    var flags = [true,false];
    assert(flags[0] && !flags[1]);
}
"@ 0
    CheckProgram 'func main(){var a=[0;256]; for i in 0..256 {a[i]=i;} var sum=0;for x in a {sum+=x;} assert(sum==32640);}' 0
    foreach ($bad in @('var x: [u8;2]=[1];','var x=[1,true];','var x=[1;0];',
        'var x=[1;257];','const x=[1]; x[0]=2;', 'var x=["owned"];',
        'for i in 0..2 {i+=1;}', 'var x=popcount(-1);','var x=0x;',
        'var x: [u8;1]=[256];', 'var x=[1]; x[false]=0;')) {
        CheckProgram "func main(){ $bad }" 'reject'
    }
    foreach ($bad in @('var x=[1]; println(x[-1]);','var x=[1]; x[1]=2;',
        'var x: [u8;1]=[255]; x[0]+=1;', 'println(abs(as_i8(-128)));',
        'println(clamp(0,2,1));')) {
        CheckProgram "func main(){ $bad }" 1
    }
    $output = & $Compiler run arrays.nux --tiny
    if ($LASTEXITCODE -or ($output -join ',') -ne '2,30,3,2,6,8,4') { throw 'array sample' }
    & $Compiler object arrays.nux out/arrays.o --tiny --target cortex-m4
    if ($LASTEXITCODE) { throw 'cross compilation failed' }
    Write-Host 'Array and numeric tests passed.'
} finally { Pop-Location }
