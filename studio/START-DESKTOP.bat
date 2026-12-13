@echo off
setlocal
cd /d "%~dp0"
if defined IDF_PATH (
  python "%~dp0studio.py"
  goto finish
)
if defined VIRTUAL_ENV (
  python "%~dp0studio.py"
  goto finish
)
where py.exe >nul 2>nul
if not errorlevel 1 (
  py -3 "%~dp0studio.py"
  goto finish
)
where python.exe >nul 2>nul
if not errorlevel 1 (
  python "%~dp0studio.py"
  goto finish
)
echo Python 3 is required. Install from https://www.python.org/downloads/windows/
echo Enable Tcl/Tk and Add Python to PATH in the installer.
pause
exit /b 1
:finish
if errorlevel 1 pause
