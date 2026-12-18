@echo off
cd /d "%~dp0"
where py >nul 2>nul
if errorlevel 1 (
  python esp_lab.py
) else (
  py -3 esp_lab.py
)
if errorlevel 1 pause
