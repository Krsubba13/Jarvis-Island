@echo off
setlocal
set "NODE_PATH=%~dp0..\.tools\ui-test\node_modules;%NODE_PATH%"
node "%~dp0Live.cjs" %*
if errorlevel 1 exit /b 1
