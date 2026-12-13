@echo off
setlocal
if "%~1"=="" (
    echo Usage: npp-run.cmd path\to\program.npp
    echo.
    set /p "NPP_CLOSE=Press Enter to close this window..."
    exit /b 2
)
"%~dp0npp.exe" "%~1"
set "NPP_EXIT=%ERRORLEVEL%"
echo(
echo N++ finished with exit code %NPP_EXIT%.
echo(
set /p "NPP_CLOSE=Press Enter to close this window..."
exit /b %NPP_EXIT%
