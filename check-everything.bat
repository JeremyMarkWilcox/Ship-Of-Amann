@echo off
rem Check everything (M18, docs\CHECK_EVERYTHING.md): the data check, the regression scripts, the story run and
rem the recorded sounds, one after another; the report is shown at the end. The list: tools\port\check\everything.txt
rem "check-everything.bat quick": the quick list, tools\port\check\quick.txt (the data check, the sound and bug scripts)
rem "check-everything.bat release" (or "release quick"): the same with build\release's exe, the testers' build, before
rem each zip (the test audit, item 7). Any folder under build\ works: "check-everything.bat <folder> [quick]". The
rem report is in that folder's logs; a folder other than dev44 compares its screenshots with dev44's approved copies.
cd /d "%~dp0"
set "BUILD=dev44"
if not "%~1"=="" if exist "build\%~1\*" (
  set "BUILD=%~1"
  shift
)
set "LIST=%~1"
set "EXE=build\%BUILD%\ship-of-amann.exe"
if not exist "%EXE%" (
  echo %EXE% is not built yet.
  if /i "%BUILD%"=="release" echo README.md, "A build for testers", says how to build it.
  pause
  exit /b 2
)
rem a build other than dev44: its screenshots compared with the Debug build's approved copies (new and newer ones copied)
if /i not "%BUILD%"=="dev44" if exist "build\dev44\screens\approved\*.png" (
  echo The screenshots are compared with build\dev44's approved copies, copied to build\%BUILD%\screens\approved.
  xcopy "build\dev44\screens\approved" "build\%BUILD%\screens\approved\" /d /e /i /q /y >nul
)
if "%LIST%"=="" (
  echo Checking everything with build\%BUILD%: the game opens and closes by itself for each run, about two hours in all.
  start "" /wait "%EXE%" --check-everything
) else if /i "%LIST%"=="quick" (
  echo Checking the quick list with build\%BUILD%: the game opens and closes by itself for each run, about 40 minutes in all.
  start "" /wait "%EXE%" --check-everything quick
) else (
  echo Checking the list %LIST% with build\%BUILD%: the game opens and closes by itself for each run.
  start "" /wait "%EXE%" --check-everything %LIST%
)
echo.
type "build\%BUILD%\logs\check-everything.txt"
echo.
pause
