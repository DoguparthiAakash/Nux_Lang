param([string]$Platform,[string]$Jdk)
$ErrorActionPreference='Stop'
New-Item -Force -ItemType Directory out/classes | Out-Null
& "$Jdk/bin/javac.exe" --release 17 -classpath "$Platform/plugins/*" -d out/classes eclipse/Builder.java eclipse/Editor.java
if($LASTEXITCODE){throw 'javac failed'}
& "$Jdk/bin/jar.exe" cfm out/org.nux.compiler_1.1.0.jar eclipse/MANIFEST.MF -C out/classes nux -C eclipse plugin.xml
if($LASTEXITCODE){throw 'jar failed'}
