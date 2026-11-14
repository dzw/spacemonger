@echo off
rem ============================================================================
rem  Runs the locally built SpaceMonger.
rem
rem  Picks the freshest available build output and passes any arguments
rem  straight through to the exe:
rem
rem     run.bat                     just start the app
rem     run.bat D:\some\folder      start and scan that path immediately
rem     run.bat --maximized         command-line options (see: run.bat --help)
rem
rem  If nothing has been built yet, run build.bat first.
rem ============================================================================

setlocal EnableExtensions

set "ROOT=%~dp0"
set "EXE="

if exist "%ROOT%build\vs2026-x64\Release\SpaceMonger.exe" (
    set "EXE=%ROOT%build\vs2026-x64\Release\SpaceMonger.exe"
)
if not defined EXE if exist "%ROOT%build\vs2026-x64\Release-new\SpaceMonger.exe" (
    set "EXE=%ROOT%build\vs2026-x64\Release-new\SpaceMonger.exe"
)
if not defined EXE if exist "%ROOT%build\vs2026-x64\Release3\SpaceMonger.exe" (
    set "EXE=%ROOT%build\vs2026-x64\Release3\SpaceMonger.exe"
)

if not defined EXE (
    echo No built SpaceMonger.exe found in build\vs2026-x64\.
    echo Run build.bat first, then run.bat again.
    exit /b 1
)

echo Starting: %EXE%
if not "%~1"=="" echo Arguments: %~1
start "" "%EXE%" %*
endlocal
