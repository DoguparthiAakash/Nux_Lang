@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "nux=%~dp0out\nux.exe"
if not exist "%nux%" (
    echo Nux preview is missing. Run bootstrap.ps1 first. 1>&2
    exit /b 1
)
if "%~1"=="legacy-run" goto tools
if "%~1"=="legacy-build" goto tools
if "%~1"=="self-build" goto tools
goto launch

:tools
where.exe cl.exe >nul 2>&1
if not errorlevel 1 if defined INCLUDE if defined LIB if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto launch
set "finder=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%finder%" goto missing
set "vs="
for /f "usebackq delims=" %%V in (`"%finder%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vs=%%V"
if not defined vs goto missing
set "VSCMD_START_DIR=%CD%"
call "%vs%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto missing

:launch
"%nux%" %*
exit /b %errorlevel%

:missing
echo Nux needs Visual Studio C++ x64 Build Tools and the Windows SDK. 1>&2
exit /b 1
