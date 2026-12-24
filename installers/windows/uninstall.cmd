@echo off
rem uninstall.cmd — remove a Nux installation on Windows
rem
rem The work is done by install.ps1 -Uninstall, so there is one description of what "installed" means.

setlocal
set "SCRIPT_DIR=%~dp0"

where powershell >nul 2>nul
if errorlevel 1 (
    pwsh -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%SCRIPT_DIR%install.ps1" -Uninstall %*
    exit /b %errorlevel%
)

powershell -NoProfile -NoLogo -ExecutionPolicy Bypass -File "%SCRIPT_DIR%install.ps1" -Uninstall %*
exit /b %errorlevel%
