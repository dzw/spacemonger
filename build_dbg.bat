@echo off
rem ============================================================================
rem  Local one-shot DEBUG build for SpaceMonger.
rem
rem  Same caveats as build.bat:
rem   - This machine's VS "18 2026" Community ships only Spectre-mitigated MFC
rem     libraries, so MSBuild needs /p:SpectreMitigation=Spectre or it fails
rem     with MSB8041.
rem   - Exactly ONE output directory per config: build\vs2026-x64\Debug\.
rem     A running instance from this tree locks its own exe (LNK1104), so this
rem     script ends same-tree instances before linking instead of redirecting
rem     into a second directory (the old Debug-new\ redirect left divergent
rem     exes around and caused "the fix doesn't work" reports from stale
rem     binaries).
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

rem --- Make sure the output file is not locked ---------------------------------
rem Probe OUR Debug\SpaceMonger.exe for an exclusive write lock (a running
rem instance from this tree holds it). End same-tree instances automatically;
rem copies from other locations are left alone. No output redirect.
set "EXE=%BUILDDIR%\Debug\SpaceMonger.exe"
if exist "%EXE%" (
    powershell -NoProfile -Command ^
        "try { $fs = [IO.File]::Open('%EXE%', 'Open', 'ReadWrite', 'None'); $fs.Close() } catch { exit 1 }" >nul 2>nul
    if errorlevel 1 (
        echo A SpaceMonger.exe from this tree is running - ending it ...
        powershell -NoProfile -Command ^
            "Get-Process SpaceMonger -ErrorAction SilentlyContinue | Where-Object { $_.Path -like '%BUILDDIR%\*' } | Stop-Process -Force" >nul 2>nul
        ping -n 3 127.0.0.1 >nul
        powershell -NoProfile -Command ^
            "try { $fs = [IO.File]::Open('%EXE%', 'Open', 'ReadWrite', 'None'); $fs.Close() } catch { exit 1 }" >nul 2>nul
        if errorlevel 1 (
            echo ERROR: %EXE% is still locked - the instance runs elevated and
            echo cannot be ended from this console. Close it manually and
            echo run this script again.
            exit /b 1
        )
        echo Instance ended.
    )
)

rem --- Build -------------------------------------------------------------------
echo [2/3] Building %CONFIG% ...
cmake --build "%BUILDDIR%" --config %CONFIG% -- -p:SpectreMitigation=Spectre
if errorlevel 1 (
    rem Transient LNK1104 happens when antivirus holds a freshly written exe.
    echo retry after a short wait.
    ping -n 4 127.0.0.1 >nul
    cmake --build "%BUILDDIR%" --config %CONFIG% -- -p:SpectreMitigation=Spectre
    if errorlevel 1 (
        echo ERROR: build failed.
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
echo Build OK.  Executable: build\vs2026-x64\Debug\SpaceMonger.exe
endlocal

