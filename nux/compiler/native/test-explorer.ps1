param([string]$Zip,[string]$Source)
$ErrorActionPreference='Stop'
$src=(Resolve-Path $Source).Path
$archive=(Resolve-Path $Zip).Path
$target=Join-Path $env:TEMP ("nux-zip-"+[guid]::NewGuid().ToString("N"))
New-Item $target -ItemType Directory|Out-Null
$shell=New-Object -ComObject Shell.Application
$folder=$shell.NameSpace($archive)
if(!$folder -or !$folder.Items().Count){throw "Windows rejected $archive"}
$files=@(Get-ChildItem -LiteralPath $src -Recurse -File)
$shell.NameSpace($target).CopyHere($folder.Items(),4+16+1024)
$deadline=(Get-Date).AddSeconds(150)
foreach($file in $files){
    $copy=Join-Path $target $file.FullName.Substring($src.Length+1)
    $expected=(Get-FileHash -LiteralPath $file.FullName).Hash
    do {
        $actual=$null
        if(Test-Path -LiteralPath $copy){
            try {$actual=(Get-FileHash -LiteralPath $copy).Hash} catch {}
        }
        if($actual -eq $expected){break}
        if((Get-Date) -gt $deadline){throw "Missing or mismatched $copy"}
        Start-Sleep -Milliseconds 200
    } while($true)
}
if(@(Get-ChildItem $target -Recurse -File).Count -ne $files.Count){throw 'unexpected extracted files'}
Write-Host "Explorer extracted and verified $($files.Count) files."
& "$target/nux.exe" doctor
if($LASTEXITCODE){throw 'Extracted SDK failed'}

