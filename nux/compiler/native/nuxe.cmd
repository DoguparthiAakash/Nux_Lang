@echo off
if not exist "%~dp0out\preview-18\nuxe.exe" (
    echo Native host missing. Use the installed nuxe.exe or build the Windows hosts. 1>&2
    exit /b 1
)
"%~dp0out\preview-18\nuxe.exe" %*
exit /b %errorlevel%
