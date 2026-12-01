@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "HERE=%~dp0"
set "OUT=%HERE%..\out"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR exit /b 1
call "%VSDIR%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul || exit /b 1
if not exist "%OUT%" mkdir "%OUT%" || exit /b 1
pushd "%OUT%" || exit /b 1
cl /nologo /O2 /MT /W4 /WX /EHsc /DUNICODE /D_UNICODE /std:c++17 "%HERE%test_directory.cpp" /Fe:test_directory.exe /link advapi32.lib ole32.lib || exit /b 1
test_directory.exe
set "RC=%errorlevel%"
popd
exit /b %RC%
