@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "PYTHONPATH=%~dp0src"
set "PYTHONUTF8=1"
call "%~dp0src\riftstone\data\toolkit-python.cmd"
if not defined RS_EXE (
  echo Riftstone Audio needs Python 3.11 or newer; Python 3.12 is supported.
  exit /b 9009
)
"%RS_EXE%" %RS_ARGS% -P -B -m riftstone.audio_cli %*
exit /b %ERRORLEVEL%
