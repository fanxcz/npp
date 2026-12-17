@echo off
setlocal
cd /d "%~dp0"
if not exist "bin\npp.exe" (
  echo Extract the full Signal Lab archive before starting Studio.
  pause
  exit /b 1
)
python -X utf8 -B -c "import sys,tkinter; sys.exit(sys.version_info < (3,12))" >nul 2>nul
if errorlevel 1 (
  echo Install Python 3.12 or newer with Tcl/Tk and add python.exe to PATH.
  pause
  exit /b 1
)
set "NPP_COMPILER=%CD%\bin\npp.exe"
python -X utf8 -B studio.py %*
if errorlevel 1 (
  echo Studio did not start correctly. See the messages above.
  pause
  exit /b 1
)
