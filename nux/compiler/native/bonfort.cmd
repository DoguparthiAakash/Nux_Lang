@echo off
if not exist "%~dp0out\preview-21\bonfort.exe" (
    echo Native host missing. Use the installed bonfort.exe or build the Windows hosts. 1>&2
    exit /b 1
)
"%~dp0out\preview-21\bonfort.exe" %*
exit /b %errorlevel%
