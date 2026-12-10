$ErrorActionPreference='Stop'
if(Test-Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Nux.Portable.Preview26_is1'){throw 'Setup already installed'}
$root=Join-Path $PSScriptRoot ('out/setup-test-'+[guid]::NewGuid())
function Launch($path,$parameters){
    $proc=Start-Process -WindowStyle Hidden -Wait -PassThru -FilePath $path -ArgumentList $parameters
    if($proc.ExitCode){throw "$path failed with $($proc.ExitCode)"}
}
Launch "$PSScriptRoot/out/Nux-26-Setup-x64.exe" ('/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /NOICONS /DIR="'+$root+'"')
try{
    & "$root/nux.exe" doctor
    if($LASTEXITCODE){throw 'doctor failed'}
    if((& "$root/nux.exe" run "$root/native/weekday.nux") -ne 'Tuesday' -or $LASTEXITCODE){throw 'SDK failed'}
    & "$root/nux.exe" verify-frontend
    if($LASTEXITCODE){throw 'frontend failed'}
}finally{Launch "$root/unins000.exe" '/VERYSILENT /NORESTART'}
if(Test-Path "$root/nux.exe"){throw 'SDK uninstall failed'}
Launch "$PSScriptRoot/out/Nux-26-Legacy-Test-Setup-x86.exe" "/S /D=$root"
try{
    if((& "$root/NuxTest.exe") -ne 'Tuesday' -or $LASTEXITCODE){throw 'legacy test failed'}
}finally{Launch "$root/UninstallNuxTest.exe" '/S'}
if(Test-Path "$root/NuxTest.exe"){throw 'demo uninstall failed'}
'Both installers and uninstallers passed.'
