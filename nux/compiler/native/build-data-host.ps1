$ErrorActionPreference='Stop'
$framework=Join-Path $env:SystemRoot 'Microsoft.NET/Framework64/v4.0.30319'
& "$framework/csc.exe" /nologo /optimize+ /target:exe /out:out/nux-data.exe /r:System.IO.Compression.dll /r:System.Xml.Linq.dll /r:System.Web.Extensions.dll "/r:$framework/Microsoft.VisualBasic.dll" data_host.cs data_profile.cs
if($LASTEXITCODE){throw 'data adapter build failed'}
if(!(Get-Command cl.exe -ErrorAction SilentlyContinue)){. "$PSScriptRoot/tools.ps1"}
cl /nologo /std:c++20 /EHsc /O2 /MT /LD data_runtime.cpp /Foout/data_runtime.obj /Feout/nux-data-runtime.dll /link /IMPLIB:out/nux-data-runtime.lib
if($LASTEXITCODE){throw 'data runtime build failed'}
