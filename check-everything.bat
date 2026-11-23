@echo off
rem Check everything (M18, docs\CHECK_EVERYTHING.md): the data check, the regression scripts, the story run and
rem the recorded sounds, one after another; the report is shown at the end. The list: tools\port\check\everything.txt
cd /d "%~dp0"
if not exist build\dev44\ship-of-amann.exe (
  echo build\dev44\ship-of-amann.exe is not built yet.
  pause
  exit /b 2
)
echo Checking everything: the game opens and closes by itself for each run, about two hours in all.
start "" /wait build\dev44\ship-of-amann.exe --check-everything
echo.
type build\dev44\logs\check-everything.txt
echo.
pause
