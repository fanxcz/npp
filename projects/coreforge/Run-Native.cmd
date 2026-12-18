@echo off
cd /d "%~dp0"
set "program=%~1"
if not defined program set "program=blink.bin"
CoreForge.exe < "%program%" > "last-run.ndjson"
if errorlevel 1 echo Execution stopped with an error.
type "last-run.ndjson"
pause
