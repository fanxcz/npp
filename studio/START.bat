@echo off
setlocal
cd /d "%~dp0.."
set "NPP_STUDIO_ROOT=%CD%"
if not defined NPP_COMPILER if exist "%CD%\bin\npp.exe" set "NPP_COMPILER=%CD%\bin\npp.exe"
if not defined NPP_COMPILER if exist "%CD%\build\npp.exe" set "NPP_COMPILER=%CD%\build\npp.exe"
if not defined NPP_COMPILER for /f "delims=" %%I in ('where npp.exe 2^>nul') do if not defined NPP_COMPILER set "NPP_COMPILER=%%I"
if not defined NPP_COMPILER (
  echo Install N++ or build the compiler in build\ first.
  pause
  exit /b 1
)
if exist "%CD%\studio\NppStudio.exe" goto launch
"%NPP_COMPILER%" check studio\main.npp || goto failed
"%NPP_COMPILER%" build studio\main.npp --backend llvm -o studio\NppStudio.exe || goto failed
:launch
studio\NppStudio.exe
if errorlevel 1 goto failed
exit /b 0
:failed
echo Studio failed. See the compiler output above.
pause
exit /b 1
