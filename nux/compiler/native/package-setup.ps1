$ErrorActionPreference='Stop'
Push-Location $PSScriptRoot
try {
    $sdk='out/preview-18'
    Copy-Item LEGACY.md $sdk -Force
    foreach($pair in 'windows-x86:Nux-Test-x86.exe','linux-i386:Nux-Test-i386.elf','macos-x64:Nux-Test-Intel.macho'){
        $target,$name=$pair.Split(':')
        & "$sdk/nux.exe" build "$sdk/native/weekday.nux" "out/$name" --target $target
        if($LASTEXITCODE){throw "failed to build $target"}
    }
    $pf=[Environment]::GetFolderPath('ProgramFilesX86')
    & "$pf/NSIS/makensis.exe" /V2 legacy-app.nsi
    if($LASTEXITCODE){throw 'legacy installer failed'}
    & "$pf/Inno Setup 6/ISCC.exe" /Q setup.iss
    if($LASTEXITCODE){throw 'SDK installer failed'}
    $zip="$pwd/out/Nux-18-Windows-x64.zip"
    $temp="$pwd/out/$([guid]::NewGuid()).zip"
    [IO.Compression.ZipFile]::CreateFromDirectory("$pwd/$sdk",$temp,[IO.Compression.CompressionLevel]::Optimal,$false)
    Move-Item $temp $zip -Force
    Get-FileHash $zip,out/Nux-18*.exe,out/Nux-Test-*,out/org.nux.compiler_*.jar |
      ForEach-Object {"$($_.Hash)  $(Split-Path $_.Path -Leaf)"} | Set-Content out/SHA256SUMS-18.txt -Encoding ascii
} finally {Pop-Location}

