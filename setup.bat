@echo off
rem One-click setup for a fresh PC: installs dependencies, then builds Fractal.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\install_dependencies.ps1" %*
if errorlevel 1 goto :fail
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\build.ps1"
if errorlevel 1 goto :fail
echo.
echo Done. Run build\Release\Fractal.exe
pause
exit /b 0
:fail
echo.
echo Setup failed - see messages above.
pause
exit /b 1
