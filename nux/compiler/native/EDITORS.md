# Nux Preview 18 editors

## VS Code

Install out/nux-lang-0.18.0.vsix using Extensions > Install from VSIX,
then reload. Open a trusted local folder and save a .nux file.
Type main and accept the snippet, or paste this program.

```nux
func main(){ println("Hello from Nux"); }
```

Click Run in the editor title bar. Search Nux in the command palette
for Check, Run, Build, Test, Inspect, Doctor and Play. Check on save
updates Problems. Set nux.checkOnSave to false to disable it.
Set nux.compilerPath in user settings if auto-detection fails.

Inside a Bonfort project, commands operate on the entire project.
Save other modified files first. Add dependencies with nux add NAME.
Test requires a project. Suggestions read declarations in the active
file and imported bundled libraries and groups, including aliases.
Suggestions do not resolve local packages, locked revisions or types.
Diagnostics use line numbers for primary source errors. Other errors
include the compiler output and may appear at the start of the file.

## Eclipse Platform 4.34 with Java 17 or newer

Close Eclipse. Replace the older org.nux.compiler JAR in dropins
with out/org.nux.compiler_1.1.0.jar. Start Eclipse with -clean once.
Open .nux files with Nux Editor for syntax highlighting.

For builds, create a Bonfort project with nux new demo. Copy
eclipse/project.xml to demo/.project and change NuxProject to demo.
For existing projects merge only the buildCommand into buildSpec.
Import via File > Import > Existing Projects into Workspace.
Project > Build Project compiles the app and reports errors in Problems.
Use a full build after external dependency changes.
Set NUX_ECLIPSE_COMPILER to an absolute SDK launcher path before
starting Eclipse if auto-detection fails.

Both editors look for the Windows account installation under
AppData/Local/Nux/current and then Programs/Nux/preview-16.
VS Code also detects Programs/Nux/preview-18. For a separate Preview 18
installer with Eclipse, set NUX_ECLIPSE_COMPILER explicitly.
Use trusted projects and SDKs only. Neither integration includes
a debugger or a full language server.
