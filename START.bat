@echo off
setlocal
cd /d "%~dp0"
if exist "Studio.exe" (
  start "" "%~dp0Studio.exe"
  exit /b
)
call studio\START-DESKTOP.bat
