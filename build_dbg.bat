@echo off
rem ============================================================================
rem  Local one-shot DEBUG build for SpaceMonger.
rem
rem  Same caveats as build.bat:
rem   - This machine's VS "18 2026" Community ships only Spectre-mitigated MFC
rem     libraries, so MSBuild needs /p:SpectreMitigation=Spectre or it fails
rem     with MSB8041.
rem   - A running SpaceMonger.exe locks its own file and the final link would
rem     fail with LNK1104. Instead of the "any instance running" check build.bat
rem     uses (which the always-running D:\ndisk copy trips), this script probes
rem     whether OUR Debug\SpaceMonger.exe is actually locked, and only then
rem     redirects the output into build\vs2026-x64\Debug-new\.
rem
rem  The VS generator is multi-config, so this shares the existing build tree
rem  with the Release build; Debug PDBs are emitted next to the exe, so the
rem  debugger (and crash dumps) show symbols directly.
rem
rem  Usage:
rem     build_dbg.bat          build Debug + run the test suite
rem     build_dbg.bat quick    build Debug only (skip tests)
rem ============================================================================

setlocal EnableExtensions

set "CONFIG=Debug"
set "BUILDDIR=%~dp0build\vs2026-x64"
set "SKIP_TESTS="

if /I "%~1"=="quick" set "SKIP_TESTS=1"

where cmake >nul 2>nul
if errorlevel 1 (
    echo ERROR: cmake was not found in PATH.
    exit /b 1
)

rem --- Configure (first run only; the cache keeps the generator afterwards) ---
if not exist "%BUILDDIR%\CMakeCache.txt" (
    echo [1/3] Configuring %BUILDDIR% ...
    cmake -S "%~dp0" -B "%BUILDDIR%" -G "Visual Studio 18 2026" -A x64
    if errorlevel 1 (
        echo ERROR: configure failed. This script expects the VS 18 2026
        echo generator ^(installed here^); for CI-style VS2022 builds use the
        echo vs2022-* presets documented in BUILDING.md.
        exit /b 1
    )
) else (
    echo [1/3] Build tree already configured: %BUILDDIR%
)

rem --- Decide the output directory -------------------------------------------
rem Probe OUR Debug\SpaceMonger.exe for an exclusive write lock (a running
rem instance from this tree holds it). The probe opens and closes the file
rem without modifying it. Only a real lock redirects the build.
set "DBGEXE=%BUILDDIR%\Debug\SpaceMonger.exe"
set "OUTARGS="
set "OUTDESC=build\vs2026-x64\Debug\"
if exist "%DBGEXE%" (
    powershell -NoProfile -Command ^
        "try { $fs = [IO.File]::Open('%DBGEXE%', 'Open', 'ReadWrite', 'None'); $fs.Close() } catch { exit 1 }" >nul 2>nul
    if errorlevel 1 (
        echo A SpaceMonger.exe instance from this tree is running: Debug\ is locked.
        echo Building into build\vs2026-x64\Debug-new\ instead.
        set "OUTARGS=-p:OutDir=%BUILDDIR%\Debug-new\\"
        set "OUTDESC=build\vs2026-x64\Debug-new\"
        echo ^(Tests are skipped in this pass: they would run against the
        echo  stale Debug test binaries. Close the instance and re-run.^)
        set "SKIP_TESTS=1"
    )
)

rem --- Build -------------------------------------------------------------------
echo [2/3] Building %CONFIG% ...
cmake --build "%BUILDDIR%" --config %CONFIG% -- -p:SpectreMitigation=Spectre %OUTARGS%
if errorlevel 1 (
    rem Transient LNK1104 happens when antivirus holds a freshly written exe,
    rem or an instance was started between the lock check and the link. One
    echo retry after a short wait.
    timeout /t 3 /nobreak >nul
    cmake --build "%BUILDDIR%" --config %CONFIG% -- -p:SpectreMitigation=Spectre %OUTARGS%
    if errorlevel 1 (
        echo ERROR: build failed. If the error is LNK1104 on SpaceMonger.exe,
        echo close the running SpaceMonger instance from this tree and run this
        echo script again.
        exit /b 1
    )
)

rem --- Tests -------------------------------------------------------------------
if not "%SKIP_TESTS%"=="1" (
    echo [3/3] Running tests ...
    ctest --test-dir "%BUILDDIR%" -C %CONFIG% --output-on-failure
    if errorlevel 1 (
        echo ERROR: tests failed.
        exit /b 1
    )
) else (
    echo [3/3] Tests skipped ^(quick^).
)

echo.
echo Build OK.  Executable: %OUTDESC%SpaceMonger.exe
endlocal
