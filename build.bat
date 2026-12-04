@echo off
setlocal
cd /d "%~dp0"
if not exist dist mkdir dist
where g++ >nul 2>nul || goto msvc
where windres >nul 2>nul || goto msvc
windres ribbon.rc -O coff -o dist\ribbon.o || goto failed
g++ -std=c++17 -O2 -mwindows -municode -static ribbon.cpp dist\ribbon.o -o dist\RibbonStudio.exe -lole32 -luuid -lcomctl32 -lwinmm -lgdi32 -luser32 -lcomdlg32 -lshell32 || goto failed
goto installer

:msvc
where cl >nul 2>nul && goto compilemsvc
set "locator=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%locator%" goto missing
for /f "usebackq delims=" %%i in (`"%locator%" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do call "%%i\VC\Auxiliary\Build\vcvars64.bat"
where cl >nul 2>nul || goto missing
:compilemsvc
rc /nologo /fo dist\ribbon.res ribbon.rc || goto failed
cl /nologo /std:c++17 /EHsc /O2 /MT /Fo:dist\ribbon.obj /Fe:dist\RibbonStudio.exe ribbon.cpp dist\ribbon.res /link /SUBSYSTEM:WINDOWS /MANIFEST:NO || goto failed

:installer
echo Built dist\RibbonStudio.exe
set "compiler=ISCC.exe"
where ISCC >nul 2>nul && goto setup
set "compiler=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if exist "%compiler%" goto setup
set "compiler=%LOCALAPPDATA%\Programs\Inno Setup 6\ISCC.exe"
if not exist "%compiler%" exit /b 0
:setup
"%compiler%" RibbonSetup.iss || goto failed
exit /b 0

:missing
echo Install MinGW-w64 with g++ and windres, or Visual Studio C++ Build Tools with Windows SDK.
:failed
echo Build failed. See the preceding compiler message.
pause
exit /b 1
