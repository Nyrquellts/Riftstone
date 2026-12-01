@echo off
setlocal EnableExtensions DisableDelayedExpansion
where py >nul 2>nul
if errorlevel 1 goto python
py -3 "%~dp0apply_toolkit_update.py" %*
goto done
:python
python "%~dp0apply_toolkit_update.py" %*
:done
set "RESULT=%errorlevel%"
if "%~1"=="" pause
exit /b %RESULT%
