@echo off
setlocal
cd /d "%~dp0"

net session >nul 2>&1
if errorlevel 1 (
  echo Please right-click this file and choose "Run as administrator".
  pause
  exit /b 1
)

set "DST64=%ProgramFiles%\CangjieIME"
set "DST32=%ProgramFiles(x86)%\CangjieIME"

if not exist "build64\Release\CangjieIME.dll" goto :nobuild

echo Installing 64-bit version to "%DST64%"
if not exist "%DST64%" mkdir "%DST64%"
copy /y "build64\Release\CangjieIME.dll" "%DST64%\" >nul
copy /y "build64\Release\CangjieSettings.exe" "%DST64%\" >nul
copy /y "data\cangjie5.txt" "%DST64%\" >nul
copy /y "data\cangjie3.txt" "%DST64%\" >nul
copy /y "data\phrases.txt" "%DST64%\" >nul
regsvr32 /s "%DST64%\CangjieIME.dll"
if errorlevel 1 goto :regfail

if not exist "build32\Release\CangjieIME.dll" goto :done32
echo Installing 32-bit version to "%DST32%"
if not exist "%DST32%" mkdir "%DST32%"
copy /y "build32\Release\CangjieIME.dll" "%DST32%\" >nul
copy /y "build32\Release\CangjieSettings.exe" "%DST32%\" >nul
copy /y "data\cangjie5.txt" "%DST32%\" >nul
copy /y "data\cangjie3.txt" "%DST32%\" >nul
copy /y "data\phrases.txt" "%DST32%\" >nul
"%SystemRoot%\SysWOW64\regsvr32.exe" /s "%DST32%\CangjieIME.dll"
if errorlevel 1 goto :regfail
:done32

echo Adding the IME to the keyboard list of the current user...
"%DST64%\CangjieSettings.exe" /enable

echo.
echo Installed. Check: Settings ^> Time and language ^> Language and region ^>
echo   Chinese (Traditional, Taiwan) ^> Language options ^> Keyboards
echo (two items: Jiang Cangjie and Jiang Cangjie Quick) then switch with Win+Space. If it is not listed, sign out and sign in again.
pause
exit /b 0

:nobuild
echo build64\Release\CangjieIME.dll not found. Run build.bat first.
pause
exit /b 1

:regfail
echo regsvr32 failed.
pause
exit /b 1
