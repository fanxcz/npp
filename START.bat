@echo off
setlocal
cd /d "%~dp0"
if "%~1"=="--smoke" if exist "python\python.exe" (
  "%~dp0python\python.exe" -E -s "%~dp0studio.py" --smoke
  exit /b
)
if exist "Studio.exe" (
  start "" "%~dp0Studio.exe"
  exit /b
)
call studio\START-DESKTOP.bat
