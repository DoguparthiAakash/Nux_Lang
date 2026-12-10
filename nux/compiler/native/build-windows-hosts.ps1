# Development only. No Python, Cargo or network access.
$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    . .\tools.ps1
    .\build-data-host.ps1
    $hashes=@{
        'json.hpp'='9BEA4C8066EF4A1C206B2BE5A36302F8926F7FDC6087AF5D20B417D0CF103EA6'
        'toml.hpp'='6B5172AD4DD6519AEC67B919181FA7A38A2234131E5B2AFA232DFE444819783E'
        'wt.zip'='223AA083396C4501783E0013237620BC62AFB37E0C695F7DEEA727123D649E2C'
    }
    foreach($name in $hashes.Keys){
        if((Get-FileHash "out/vendor/$name").Hash -ne $hashes[$name]){throw "Unexpected $name"}
    }
    Expand-Archive out/vendor/wt.zip out/vendor -Force
    $wt='out/vendor/wasmtime-v51.0.0-x86_64-windows-c-api'
    Copy-Item "$wt/lib/wasmtime.dll" out -Force
    $flags=@('/nologo','/std:c++20','/EHsc','/O2','/MT','/Iout/vendor')
    cl @flags "/I$wt/include" nuxe_host.cpp /Foout/host.obj /Feout/nuxe.exe "$wt/lib/wasmtime.dll.lib" bcrypt.lib user32.lib gdi32.lib
    if($LASTEXITCODE){throw 'engine build failed'}
    cl @flags bonfort_host.cpp /Foout/manager.obj /Feout/bonfort.exe bcrypt.lib
    if($LASTEXITCODE){throw 'manager build failed'}
    cl @flags builder_host.cpp /Foout/builder.obj /Feout/nux-builder.exe
    if($LASTEXITCODE){throw 'builder host failed'}
    cl @flags service_host.cpp /Foout/service.obj /Feout/nux-service.exe ws2_32.lib winsqlite3.lib
    if($LASTEXITCODE){throw 'service build failed'}
    rc /nologo /fo out/nux.res nux.rc
    if($LASTEXITCODE){throw "resource build failed"}
    cl @flags sdk_launcher.cpp out/nux.res /Foout/launch26.obj /Feout/launch26.exe
    if($LASTEXITCODE){throw 'launcher build failed'}
    .\out\nux.exe self-build out/compiler26.exe
    if($LASTEXITCODE){throw 'compiler build failed'}
    .\out\compiler26.exe rebuild-frontend out/next-frontend.dll
    if($LASTEXITCODE){throw 'frontend build failed'}
    Move-Item out/next-frontend.dll out/frontend.dll -Force
    .\stage-windows.ps1
} finally { Pop-Location }
