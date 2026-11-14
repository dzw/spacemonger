@echo off
rem ============================================================================
rem  Local one-shot build for SpaceMonger.
rem
rem  Why this script exists (differences from the CI presets):
rem   - This machine's VS "18 2026" Community ships only Spectre-mitigated MFC
rem     libraries, so MSBuild needs /p:SpectreMitigation=Spectre or it fails
rem     with MSB8041. The GitHub Actions runners have regular MFC and use the
rem     vs2022-* presets unchanged.
rem   - If a SpaceMonger.exe from this tree is currently running, its file is
rem     locked and the final link would fail with LNK1104. In that case the
rem     binaries are built into build\vs2026-x64\Release-new\ instead.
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

rem --- Decide the output directory -------------------------------------------
rem A running SpaceMonger.exe locks Release\SpaceMonger.exe (LNK1104). Build
rem into Release-new\ when one is detected so the build never fails on it.
set "OUTARGS="
set "OUTDESC=build\vs2026-x64\Release\"
tasklist 2>nul | findstr /I "SpaceMonger.exe" >nul
if not errorlevel 1 (
    echo A SpaceMonger.exe instance is running: Release\ is locked.
    echo Building into build\vs2026-x64\Release-new\ instead.
    set "OUTARGS=-p:OutDir=%BUILDDIR%\Release-new\\"
    set "OUTDESC=build\vs2026-x64\Release-new\"
	echo ^(Tests are skipped in this pass: they would run against the
	echo  stale Release test binaries. Close the instances and re-run.^)
	set "SKIP_TESTS=1"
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
        echo close the running SpaceMonger instances and run this script again.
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
