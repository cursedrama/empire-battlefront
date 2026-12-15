@echo off
setlocal
cd /d "%~dp0"
set "EB_DESKTOP=1"
echo Desktop panel - open http://127.0.0.1:48732 and keep this window open.
node src\panel.mjs
if errorlevel 1 pause
