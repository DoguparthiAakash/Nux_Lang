# Run from native after building the Windows hosts.
$ErrorActionPreference='Stop'
$dest='out/preview-21'
New-Item -Force -ItemType Directory "$dest/native/out","$dest/bonfort","$dest/llvm","$dest/licenses"|Out-Null
Copy-Item out/launch21.exe "$dest/nux.exe" -Force
Copy-Item out/compiler21.exe "$dest/native/out/nux.exe" -Force
Copy-Item out/nux-builder.exe,out/nux-service.exe,out/bonfort.exe,out/nuxe.exe,out/wasmtime.dll $dest -Force
Copy-Item *.hpp,*.inc,fields.nux,chip.nux,functions.nux,resources.nux,RESOURCES.md,compact.nux,families.nux,GROUPS.md,systems.nux,weekday.nux,recover.nux,modules.nux,cortex_runtime.nux,pack.nux,catalog.nux,boot.nux,embedded.nux,predict.nux,frontend.nux,exports.nux,compiler.nux,typed.nux,flow.nux,arrays.nux,libraries.nux,ownership.nux,example.nux,sensor.nux,BUILDERS.md,EMBEDDED.md,WINDOWS.md,README.md "$dest/native" -Force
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

Copy-Item out/frontend.dll "$dest/native/out" -Force
Copy-Item WINDOWS.md "$dest/START.md" -Force
Copy-Item BUILDERS.md,EMBEDDED.md $dest -Force

foreach($arch in 'x64','arm64','x86'){
    $dir="$dest/llvm/nux-$arch"
    New-Item -Force -ItemType Directory $dir | Out-Null
    'LIBRARY KERNEL32.dll','EXPORTS','GetStdHandle','WriteFile','ExitProcess','GetProcessHeap','HeapAlloc','HeapFree' | Set-Content out/kernel.def -Encoding ascii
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
