@echo off
setlocal
cd /d "%~dp0"
if not defined NPP_COMPILER (
 echo Set NPP_COMPILER to the absolute path to npp.exe
 exit /b 1
)
if not exist "%NPP_COMPILER%" exit /b 1
where idf.py >nul 2>nul || (echo Open ESP-IDF 5.5 command prompt first. & exit /b 1)
set "CHIP=%~1"
if not defined CHIP set "CHIP=esp32s3"
if not "%CHIP%"=="esp32s3" if not "%CHIP%"=="esp32s2" if not "%CHIP%"=="esp32c3" if not "%CHIP%"=="esp32c6" if not "%CHIP%"=="esp32" exit /b 1
set "SOURCE=%~2"
if not defined SOURCE set "SOURCE=%CD%\main\blink.npp"
if not exist "%SOURCE%" exit /b 1
for %%I in ("%SOURCE%") do set "SOURCE=%%~fI"
idf.py -B "build-%CHIP%" set-target %CHIP% || exit /b 1
idf.py -B "build-%CHIP%" "-DNPP_SOURCE=%SOURCE%" build || exit /b 1
echo Build complete. Flash separately with idf.py -B build-%CHIP% -p COMx flash
