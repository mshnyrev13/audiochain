@echo off
setlocal
set "AC_REPORT=%~dp0Diagnostics\run-%RANDOM%"
mkdir "%AC_REPORT%"
if errorlevel 1 goto failed
start "" /wait "%~dp0App\AudioChain.exe" --self-test --report-output "%AC_REPORT%\self-test.json"
if errorlevel 1 goto failed
start "" /wait "%~dp0App\AudioChain.exe" --device-report --report-output "%AC_REPORT%\devices.json"
if errorlevel 1 goto failed
start "" /wait "%~dp0App\AudioChain.exe" --ui-smoke --report-output "%AC_REPORT%\ui.json"
if errorlevel 1 goto failed
echo Diagnostics: "%AC_REPORT%"
pause
exit /b 0
:failed
echo Diagnostic failed. Keep the report folder for review.
pause
exit /b 1
