@echo off
setlocal
cd /d "%~dp0"

where cmake >nul 2>&1
if errorlevel 1 goto :nocmake

echo [1/2] Building 64-bit...
if exist build64 rd /s /q build64
cmake -S . -B build64 -A x64
if errorlevel 1 goto :fail
cmake --build build64 --config Release
if errorlevel 1 goto :fail

echo [2/2] Building 32-bit (needed by 32-bit apps)...
if exist build32 rd /s /q build32
cmake -S . -B build32 -A Win32
if errorlevel 1 goto :fail
cmake --build build32 --config Release
if errorlevel 1 goto :fail

echo.
echo Build finished. Next: run install.bat as Administrator.
exit /b 0

:nocmake
echo cmake was not found. Open "x64 Native Tools Command Prompt for VS" from the Start menu
echo and run build.bat there, or install CMake from https://cmake.org/download/
exit /b 1

:fail
echo.
echo Build FAILED. Please send me the error messages above.
exit /b 1
