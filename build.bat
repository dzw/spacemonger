@echo off
rem ============================================================================
rem  Local one-shot build for SpaceMonger.
rem
rem  Why this script exists (differences from the CI presets):
rem   - This machine's VS "18 2026" Community ships only Spectre-mitigated MFC
rem     libraries, so MSBuild needs /p:SpectreMitigation=Spectre or it fails
rem     with MSB8041. The GitHub Actions runners have regular MFC and use the
rem     vs2022-* presets unchanged.
rem   - There is exactly ONE output directory: build\vs2026-x64\Release\.
rem     A running SpaceMonger.exe from this tree locks its own file (LNK1104),
rem     so this script ends same-tree instances before linking instead of
rem     redirecting the build into a second directory (the old Release-new\
rem     redirect left several divergent exes around and caused repeated
rem     "the fix doesn't work" reports from stale binaries).
rem
rem  Usage:
rem     build.bat          build Release + run the test suite
rem     build.bat quick    build Release only (skip tests)
rem ============================================================================

setlocal EnableExtensions

set "CONFIG=Release"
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
rem Only instances from THIS build tree lock Release\SpaceMonger.exe. End those
rem automatically (copies from other locations, e.g. D:\ndisk, are left alone),
rem then re-probe. If the instance runs elevated and cannot be ended, fail
rem loudly instead of redirecting the build elsewhere.
set "EXE=%BUILDDIR%\Release\SpaceMonger.exe"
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
echo Build OK.  Executable: build\vs2026-x64\Release\SpaceMonger.exe
endlocal

