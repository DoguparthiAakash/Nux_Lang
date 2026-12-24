@echo off
rem install.cmd — the entry point on Windows
rem
rem Double-click this, or run it from a terminal:
rem
rem     install.cmd
rem     install.cmd -Prefix C:\Nux
rem     install.cmd -Uninstall
rem
rem Why this file exists: Windows refuses to run an unsigned .ps1 by default, and the refusal reads like a security
rem warning about the package rather than a policy setting on the machine. Every release of every tool written in
rem PowerShell hits this; the fix is not to sign the script, it is to give the user a file Windows will run.
rem
rem This wrapper calls PowerShell with -ExecutionPolicy Bypass for this one process only. That changes nothing on the
rem machine, needs no administrator rights, and does not touch the user's policy — which is exactly the difference between
rem an installer and a system change.

setlocal
set "SCRIPT_DIR=%~dp0"
set "PS_ARGS=-NoProfile -NoLogo -ExecutionPolicy Bypass -File ""%SCRIPT_DIR%install.ps1"""

where powershell >nul 2>nul
if errorlevel 1 (
    rem PowerShell 7 installs as pwsh and may be the only one present.
    where pwsh >nul 2>nul
    if errorlevel 1 (
        echo error: PowerShell was not found on this system.
        echo Nux needs PowerShell 5.1 or later, which ships with Windows 10 and 11.
        exit /b 1
    )
    pwsh %PS_ARGS% %*
    exit /b %errorlevel%
)

powershell %PS_ARGS% %*
set "RESULT=%errorlevel%"

rem When the script was double-clicked the window would close before the message could be read. Only pause in that case,
rem so a terminal invocation stays scriptable.
if "%RESULT%" neq "0" (
    echo.
    echo Installation failed with code %RESULT%.
    pause
)

exit /b %RESULT%
