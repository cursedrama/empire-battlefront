@echo off
setlocal
cd /d "%~dp0"
echo Fusion telemetry - keep this window open while using the dashboard.
set "shell=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if exist "%SystemRoot%\Sysnative\WindowsPowerShell\v1.0\powershell.exe" set "shell=%SystemRoot%\Sysnative\WindowsPowerShell\v1.0\powershell.exe"
"%shell%" -NoProfile -ExecutionPolicy Bypass -File ".\tools\start-fusion.ps1"
if errorlevel 1 pause
