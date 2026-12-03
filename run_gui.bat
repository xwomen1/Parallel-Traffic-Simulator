@echo off
cd /d "%~dp0"
if not exist hanoi.map (
  echo Downloading real Hanoi road data from OpenStreetMap...
  python fetch_map.py
  if errorlevel 1 goto fail
)
if not exist build\Release\traffic.exe (
  powershell -ExecutionPolicy Bypass -File build.ps1
  if errorlevel 1 goto fail
)
build\Release\traffic.exe
if errorlevel 1 goto fail
exit /b 0
:fail
pause
exit /b 1
