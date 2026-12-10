$ErrorActionPreference='Stop'
. .\tools.ps1
$wt='out/vendor/wasmtime-v51.0.0-x86_64-windows-c-api'
cl /nologo /std:c++20 /EHsc /O2 /MT /DNUX_TEST_FACET /Iout/vendor "/I$wt/include" nuxe_host.cpp /Foout/facet-test.obj /Feout/facet-test.exe "$wt/lib/wasmtime.dll.lib" bcrypt.lib user32.lib gdi32.lib
if($LASTEXITCODE){throw 'test build failed'}
.\out\facet-test.exe examples/facet/target/facet.nuxe --render-test
if($LASTEXITCODE){throw 'render test failed'}
Add-Type -AssemblyName System.Drawing
$img=[Drawing.Bitmap]::FromFile("$pwd/out/facet.bmp")
try{$img.Save("$pwd/examples/facet/preview.png",[Drawing.Imaging.ImageFormat]::Png)}
finally{$img.Dispose()}
