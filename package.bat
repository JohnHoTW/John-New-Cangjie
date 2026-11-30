@echo off
setlocal
cd /d "%~dp0"

if not exist "build64\Release\CangjieIME.dll" goto :nobuild
if not exist "build32\Release\CangjieIME.dll" goto :nobuild

echo [1/2] Creating portable zip...
if exist "dist\portable" rmdir /s /q "dist\portable"
mkdir "dist\portable\x64"
mkdir "dist\portable\x86"
copy /y "build64\Release\CangjieIME.dll" "dist\portable\x64\" >nul
copy /y "build32\Release\CangjieIME.dll" "dist\portable\x86\" >nul
copy /y "build64\Release\CangjieSettings.exe" "dist\portable\x64\" >nul
copy /y "build32\Release\CangjieSettings.exe" "dist\portable\x86\" >nul
copy /y "data\cangjie5.txt" "dist\portable\x64\" >nul
copy /y "data\cangjie3.txt" "dist\portable\x64\" >nul
copy /y "data\phrases.txt" "dist\portable\x64\" >nul
copy /y "data\cangjie5.txt" "dist\portable\x86\" >nul
copy /y "data\cangjie3.txt" "dist\portable\x86\" >nul
copy /y "data\phrases.txt" "dist\portable\x86\" >nul
copy /y "LICENSE" "dist\portable\" >nul
copy /y "NOTICE.txt" "dist\portable\" >nul
copy /y "data\LICENSE-DATA-LGPL-3.0.txt" "dist\portable\" >nul
copy /y "packaging\install_portable.bat" "dist\portable\install.bat" >nul
copy /y "packaging\uninstall_portable.bat" "dist\portable\uninstall.bat" >nul
if exist "dist\CangjieIME-portable.zip" del "dist\CangjieIME-portable.zip"
powershell -NoProfile -Command "Compress-Archive -Path 'dist\portable\*' -DestinationPath 'dist\CangjieIME-portable.zip' -Force"
echo     -^> dist\CangjieIME-portable.zip

echo [2/2] Creating installer with Inno Setup...
set "ISCC="
where ISCC.exe >nul 2>&1
if not errorlevel 1 set "ISCC=ISCC.exe"
if defined ISCC goto :runiscc
set "ISCC=%ProgramFiles%\Inno Setup 7\ISCC.exe"
if exist "%ISCC%" goto :runiscc
set "ISCC=%ProgramFiles(x86)%\Inno Setup 7\ISCC.exe"
if exist "%ISCC%" goto :runiscc
set "ISCC=%LocalAppData%\Programs\Inno Setup 7\ISCC.exe"
if exist "%ISCC%" goto :runiscc
set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if exist "%ISCC%" goto :runiscc
set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%ISCC%" goto :runiscc
set "ISCC=%LocalAppData%\Programs\Inno Setup 6\ISCC.exe"
if exist "%ISCC%" goto :runiscc
goto :noinno

:runiscc
"%ISCC%" "packaging\CangjieIME.iss"
if errorlevel 1 goto :fail
if exist "dist\CangjieIME-Setup.exe" goto :okexe
echo     Setup.exe was not created, see the messages above.
goto :end

:okexe
echo     -^> dist\CangjieIME-Setup.exe
goto :end

:noinno
echo     Inno Setup (7 or 6) was NOT found, so CangjieIME-Setup.exe was not created.
echo     Install it from https://jrsoftware.org/isdl.php and run package.bat again,
echo     or open packaging\CangjieIME.iss in "Inno Setup Compiler" and press F9.

:end
echo.
echo Done. Files are in the dist folder.
exit /b 0

:nobuild
echo Run build.bat first (both build64 and build32 must exist).
exit /b 1

:fail
echo Inno Setup failed.
exit /b 1
