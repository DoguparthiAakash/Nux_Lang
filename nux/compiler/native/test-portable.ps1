param([Parameter(Mandatory=$true)][string]$Sdk)
$ErrorActionPreference='Stop'
$dir=(Resolve-Path $Sdk).Path
$exe=Join-Path $dir nux.exe
$env:Path="$env:SystemRoot\System32"
$env:NUX_LLVM_BIN=$null
$env:NUX_COMPILER=$null
$env:PYTHONHOME='Z:\not-installed'
if(Get-Command python,py,cargo,rustc,cl,clang -ErrorAction SilentlyContinue){throw 'Unexpected tool available'}
$optionalAdapter=Join-Path $dir "native\vision_host.py"
if(Get-ChildItem $dir -Recurse -File | Where-Object { $_.FullName -ne $optionalAdapter -and $_.Name -match '(^python|\.py$|^tk\d|^tcl\d)' }){throw 'Python or Tk in SDK'}
function Check {
    & $exe @args
    if($LASTEXITCODE){throw "Failed $args"}
}
Check doctor
Check verify-frontend
Check run "$dir/native/orbit.nuxe" --render-test
Check run "$dir/native/libraries.nux" --tiny
$test=Join-Path $env:TEMP ('desk_'+[guid]::NewGuid().ToString('N'))
Check new $test --window
Push-Location $test
try {
    Check env
    Check check
    Check test
    Check build --tiny
    Check run --headless
    $app=(Get-ChildItem target/*.nuxe).FullName
    Check run $app --render-test
    $bad=[IO.File]::ReadAllBytes($app)
    $bad[52]=$bad[52] -bxor 1
    [IO.File]::WriteAllBytes((Join-Path $test broken.nuxe),$bad)
    & $exe run broken.nuxe --headless
    if(!$LASTEXITCODE){throw 'Damaged bundle accepted'}
    'func main(){while(true){}}' | Set-Content src/main.nux -Encoding ascii
    Check build
    & $exe run $app --headless
    if(!$LASTEXITCODE){throw 'Missing fuel limit'}
} finally {Pop-Location}
Write-Host 'Portable checks passed.'
