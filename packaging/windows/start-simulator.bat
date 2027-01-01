@echo off
setlocal
cd /d "%~dp0"
if not exist "rides" mkdir "rides"
bike_sim.exe --tiles tiles --rides rides
if errorlevel 1 (
  echo Simulatoren stoppede med en fejl.
  pause
)
