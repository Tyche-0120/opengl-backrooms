@echo off
setlocal
cd /d "%~dp0"
if not exist "build\QuietLevel.exe" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "scripts\build.ps1"
    if errorlevel 1 goto failed
)
"build\QuietLevel.exe" %*
if errorlevel 1 goto failed
exit /b 0
:failed
echo Build or run failed. Please read README.md.
pause
exit /b 1
