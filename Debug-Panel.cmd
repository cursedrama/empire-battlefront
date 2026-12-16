@echo off
setlocal
cd /d "%~dp0"
set "EB_DESKTOP=1"
echo Desktop panel - open the URL printed below and keep this window open.
node src\panel.mjs
if errorlevel 1 pause
