# Run from native after building the Windows hosts.
$ErrorActionPreference='Stop'
$dest='out/preview-26'
New-Item -Force -ItemType Directory "$dest/native/out","$dest/bonfort","$dest/llvm","$dest/licenses"|Out-Null
Copy-Item out/launch26.exe "$dest/nux.exe" -Force
Copy-Item out/compiler26.exe "$dest/native/out/nux.exe" -Force
Copy-Item out/nux-data.exe,out/nux-builder.exe,out/nux-service.exe,out/bonfort.exe,out/nuxe.exe,out/wasmtime.dll $dest -Force
Copy-Item *.hpp,*.inc,image_chart.nux,archive_profile.nux,data_program.nux,data_column.nux,table_chart.nux,data_lab.nux,vision_edges.nux,vision_host.py,sensor_pipeline.nux,request_flow.nux,framework_tests.nux,fields.nux,chip.nux,functions.nux,resources.nux,RESOURCES.md,compact.nux,families.nux,GROUPS.md,systems.nux,weekday.nux,recover.nux,modules.nux,cortex_runtime.nux,pack.nux,catalog.nux,boot.nux,embedded.nux,predict.nux,frontend.nux,exports.nux,compiler.nux,typed.nux,flow.nux,arrays.nux,libraries.nux,ownership.nux,example.nux,sensor.nux,BUILDERS.md,EMBEDDED.md,WINDOWS.md,README.md "$dest/native" -Force
Copy-Item stdlib "$dest/native" -Recurse -Force
Copy-Item ../bonfort/framework "$dest/bonfort" -Recurse -Force
Copy-Item ../bonfort/window.nux,../bonfort/README.md "$dest/bonfort" -Force
Copy-Item out/orbit/target/orbit.nuxe "$dest/native" -Force
Copy-Item out/vendor/*-LICENSE.txt "$dest/licenses" -Force
Copy-Item out/vendor/wasmtime-v51.0.0-x86_64-windows-c-api/LICENSE "$dest/licenses/Wasmtime.txt" -Force
$llvm=if($env:NUX_LLVM_BIN){$env:NUX_LLVM_BIN}else{"$env:ProgramFiles/LLVM/bin"}
foreach($file in 'LLVM-C.dll','lld.exe'){Copy-Item "$llvm/$file" "$dest/llvm" -Force}
if(!$env:VCToolsRedistDir){. .\tools.ps1}
foreach($file in 'msvcp140.dll','vcruntime140.dll','vcruntime140_1.dll'){
    Copy-Item "$env:VCToolsRedistDir/x64/Microsoft.VC143.CRT/$file" "$dest/llvm" -Force
}

Copy-Item out/nux-data-runtime.dll "$dest/native/out" -Force
Copy-Item out/frontend.dll "$dest/native/out" -Force
Copy-Item WINDOWS.md "$dest/START.md" -Force
Copy-Item BUILDERS.md,EMBEDDED.md $dest -Force

foreach($arch in 'x64','arm64','x86'){
    $dir="$dest/llvm/nux-$arch"
    New-Item -Force -ItemType Directory $dir | Out-Null
    'LIBRARY KERNEL32.dll','EXPORTS','GetStdHandle','WriteFile','ExitProcess','GetProcessHeap','HeapAlloc','HeapFree','LoadLibraryExW','GetProcAddress','FreeLibrary' | Set-Content out/kernel.def -Encoding ascii
    'LIBRARY ntdll.dll','EXPORTS','__chkstk','memcpy','memmove','memset' | Set-Content out/nt.def -Encoding ascii
    foreach($lib in 'kernel','nt'){
        & "$dest/llvm/lld.exe" -flavor link /lib "/machine:$arch" "/def:out/$lib.def" "/out:$dir/$lib.lib"
        if($LASTEXITCODE){throw 'cannot prepare Windows import libraries'}
    }
}
Copy-Item eclipse "$dest" -Recurse -Force

Copy-Item compat "$dest/native" -Recurse -Force
& "$PSScriptRoot/test-compat.ps1" -Sdk $dest

Copy-Item LEGACY.md $dest -Force

Copy-Item EDITORS.md $dest -Force; Copy-Item EDITORS.md "$dest/native" -Force

Copy-Item GROUPS.md $dest -Force

Copy-Item RESOURCES.md $dest -Force

Copy-Item docs $dest -Recurse -Force
$rootPath=(Resolve-Path $dest).Path
Get-ChildItem $rootPath -Recurse -File | Where-Object { $_.Extension -in '.exe','.dll' } |
    ForEach-Object { (Get-FileHash $_.FullName).Hash+'  '+$_.FullName.Substring($rootPath.Length+1) } |
    Set-Content "$dest/BINARY-SHA256.txt" -Encoding ascii
$sample="$dest/examples/facet"
New-Item -ItemType Directory $sample -Force|Out-Null
Copy-Item examples/facet/Bonfort.toml,examples/facet/Bonfort.lock,examples/facet/preview.png $sample -Force
Copy-Item examples/facet/src,examples/facet/tests $sample -Force -Recurse
$launcher=(Resolve-Path "$dest/nux.exe").Path
Push-Location $sample
try{
    & $launcher test
    if($LASTEXITCODE){throw 'Facet geometry tests failed'}
    & $launcher build
    if($LASTEXITCODE){throw 'Facet build failed'}
    & $launcher run target/facet.nuxe --headless
    if($LASTEXITCODE){throw 'Facet launch failed'}
} finally {Pop-Location}


& $launcher run "$dest/native/framework_tests.nux" --tiny
if($LASTEXITCODE){throw 'framework tests failed'}
New-Item -ItemType Directory "$dest/examples/device_lab" -Force | Out-Null
Copy-Item examples/device_lab/src,examples/device_lab/tests,examples/device_lab/nodemcu8266,examples/device_lab/esp32c3,examples/device_lab/Bonfort.*,examples/device_lab/*.nux,examples/device_lab/*.md,examples/device_lab/*.txt "$dest/examples/device_lab" -Recurse -Force
