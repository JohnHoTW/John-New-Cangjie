@echo off
setlocal

net session >nul 2>&1
if errorlevel 1 (
  echo Please right-click this file and choose "Run as administrator".
  pause
  exit /b 1
)

set "DST64=%ProgramFiles%\CangjieIME"
set "DST32=%ProgramFiles(x86)%\CangjieIME"

if exist "%DST64%\CangjieSettings.exe" "%DST64%\CangjieSettings.exe" /disable
if exist "%DST32%\CangjieIME.dll" "%SystemRoot%\SysWOW64\regsvr32.exe" /u /s "%DST32%\CangjieIME.dll"
if exist "%DST64%\CangjieIME.dll" regsvr32 /u /s "%DST64%\CangjieIME.dll"

echo Unregistered. Delete these folders after signing out or rebooting:
echo   %DST64%
echo   %DST32%
pause
