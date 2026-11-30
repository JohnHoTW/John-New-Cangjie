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

echo Installing 64-bit version to "%DST64%"
if not exist "%DST64%" mkdir "%DST64%"
copy /y "x64\*" "%DST64%\" >nul
regsvr32 /s "%DST64%\CangjieIME.dll"
if errorlevel 1 goto :regfail

echo Installing 32-bit version to "%DST32%"
if not exist "%DST32%" mkdir "%DST32%"
copy /y "x86\*" "%DST32%\" >nul
"%SystemRoot%\SysWOW64\regsvr32.exe" /s "%DST32%\CangjieIME.dll"
if errorlevel 1 goto :regfail

echo Adding the IME to the keyboard list of the current user...
"%DST64%\CangjieSettings.exe" /enable

echo.
echo Installed. Check: Settings ^> Time and language ^> Language and region ^>
echo   Chinese (Traditional, Taiwan) ^> Language options ^> Keyboards
echo (two items: Jiang Cangjie and Jiang Cangjie Quick) then switch with Win+Space. If it is not listed, sign out and sign in again.
pause
exit /b 0

:regfail
echo regsvr32 failed.
pause
exit /b 1
