@echo off
rem Called by the two Toolkit launchers. Resolve on PATH without searching the working directory.
set "RS_EXE="
set "RS_ARGS="
for %%I in (py.exe) do set "RS_EXE=%%~$PATH:I"
if not defined RS_EXE goto :python
"%RS_EXE%" -3 -I -S -c "import sys; sys.exit(sys.version_info < (3,11))" >nul 2>nul
if errorlevel 1 goto :python
set "RS_ARGS=-3"
exit /b 0

:python
for %%I in (python.exe) do set "RS_EXE=%%~$PATH:I"
if defined RS_EXE (
  "%RS_EXE%" -I -S -c "import sys; sys.exit(sys.version_info < (3,11))" >nul 2>nul
  if not errorlevel 1 exit /b 0
)
set "RS_EXE=%LOCALAPPDATA%\Programs\Python\Python313\python.exe"
if exist "%RS_EXE%" exit /b 0
set "RS_EXE="
exit /b 1
