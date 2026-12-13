@echo off
setlocal
where python.exe >nul 2>nul || (
  echo Install Python 3.11 or newer from python.org, or open ESP-IDF Command Prompt.
  pause
  exit /b 1
)
python -m pip install "esptool>=5,<6" "pyserial==3.5"
if errorlevel 1 (
  echo Installation failed. See the error above.
  pause
  exit /b 1
)
echo Serial tools installed. ESP-IDF 5.5 is required separately for firmware builds.
pause
