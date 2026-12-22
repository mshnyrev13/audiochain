@echo off
setlocal
cmake -S "%~dp0Source\AudioChain\Windows" -B "%~dp0Build" -A x64 -DAUDIOCHAIN_JUCE_SOURCE="%~dp0Dependencies\JUCE"
if errorlevel 1 exit /b 1
cmake --build "%~dp0Build" --config Release --parallel 4
if errorlevel 1 exit /b 1
ctest --test-dir "%~dp0Build" -C Release --output-on-failure
exit /b %errorlevel%
