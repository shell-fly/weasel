@echo off
setlocal enabledelayedexpansion

rem === Build Weasel (msbuild path) ===
rem Paths come from this script's own location and from vswhere, so the tree can
rem live on any drive. env.bat / weasel.props stay machine-local on purpose
rem (both are gitignored); nothing here depends on them.
set WEASEL_ROOT=%~dp0.
for %%I in ("%WEASEL_ROOT%") do set WEASEL_ROOT=%%~fI

if defined VS_INSTALL_DIR goto find_devcmd
set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
if not exist "%VSWHERE%" goto no_vs
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS_INSTALL_DIR=%%I
if defined VS_INSTALL_DIR goto find_devcmd

:no_vs
echo ERROR: could not locate a Visual Studio with the C++ toolchain.
echo        Set VS_INSTALL_DIR before running this script.
exit /b 1

:find_devcmd
if exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" goto have_devcmd
echo ERROR: VsDevCmd.bat not found under VS_INSTALL_DIR=%VS_INSTALL_DIR%
exit /b 1

:have_devcmd
call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 -no_logo

cd /d "%WEASEL_ROOT%"

if not defined BOOST_ROOT set BOOST_ROOT=%WEASEL_ROOT%\deps\boost_1_84_0
set PLATFORM_TOOLSET=v143
set BJAM_TOOLSET=msvc-14.3
set WEASEL_ROOT=%CD%
set VERSION_MAJOR=0
set VERSION_MINOR=17
set VERSION_PATCH=4
set WEASEL_VERSION=%VERSION_MAJOR%.%VERSION_MINOR%.%VERSION_PATCH%
set WEASEL_BUILD=0
set PRODUCT_VERSION=%WEASEL_VERSION%.%WEASEL_BUILD%
set FILE_VERSION=%PRODUCT_VERSION%
set RELEASE_BUILD=1

echo PRODUCT_VERSION=%PRODUCT_VERSION%
echo BOOST_ROOT=%BOOST_ROOT%
echo PLATFORM_TOOLSET=%PLATFORM_TOOLSET%
echo.

rem --- pre-flight: clang-format gate over the C++ files this build touches ----
rem The repo ships a .clang-format but no way to run it (install-clang-format.bat
rem is commented-out TODOs), so style drift was invisible until now. The gate
rem checks the files changed since origin/master -- the whole-tree baseline is
rem useless here (164886 pre-existing findings).
rem
rem Only exit 1 stops a build: that means clang-format actually wants changes.
rem 2/3/4 mean the checker itself could not run (tool missing, verdict
rem untrustworthy, stale ref) -- warn and continue, those are not the developer's
rem fault. Bypass entirely with: set WEASEL_SKIP_FORMAT=1
if defined WEASEL_SKIP_FORMAT (
  echo [format] skipped because WEASEL_SKIP_FORMAT is set
  goto format_done
)

set CHECK_FORMAT=%WEASEL_ROOT%\..\..\tools\check_format.py
for %%I in ("%CHECK_FORMAT%") do set CHECK_FORMAT=%%~fI
if not exist "%CHECK_FORMAT%" (
  echo [format] WARNING: "%CHECK_FORMAT%" not found, gate skipped
  goto format_done
)

set PYCMD=
where python >nul 2>&1
if not errorlevel 1 set PYCMD=python
if defined PYCMD goto format_run
where py >nul 2>&1
if not errorlevel 1 set PYCMD=py -3
if defined PYCMD goto format_run
echo [format] WARNING: no python interpreter on PATH, gate skipped
goto format_done

:format_run
echo [format] checking C++ files changed since origin/master ...
%PYCMD% "%CHECK_FORMAT%" origin/master
set FORMAT_RC=%errorlevel%
if not "%FORMAT_RC%"=="1" goto format_verdict
echo.
echo ERROR: clang-format wants changes in the files listed above.
echo        Fix them, or bypass this gate with: set WEASEL_SKIP_FORMAT=1
exit /b 1

:format_verdict
if "%FORMAT_RC%"=="0" goto format_done
echo [format] WARNING: gate did not run cleanly, exit %FORMAT_RC%; continuing.

:format_done
echo.

rem Generate weasel.props from template
cscript.exe //nologo render.js weasel.props BOOST_ROOT PLATFORM_TOOLSET VERSION_MAJOR VERSION_MINOR VERSION_PATCH PRODUCT_VERSION FILE_VERSION
if errorlevel 1 (
    echo ERROR: render.js failed
    exit /b 1
)

rem Build x64
echo.
echo === Building Weasel x64 Release ===
msbuild.exe weasel.sln /t:Build /p:Configuration=Release /p:Platform="x64" /p:WindowsTargetPlatformVersion=10.0.26100.0 /m /nologo /v:minimal
if errorlevel 1 (
    echo ERROR: x64 build failed
    exit /b 1
)

rem Build Win32
echo.
echo === Building Weasel Win32 Release ===
msbuild.exe weasel.sln /t:Build /p:Configuration=Release /p:Platform="Win32" /p:WindowsTargetPlatformVersion=10.0.26100.0 /m /nologo /v:minimal
if errorlevel 1 (
    echo ERROR: Win32 build failed
    exit /b 1
)

rem NSIS installer
echo.
echo === Building NSIS Installer ===
"%ProgramFiles(x86)%"\NSIS\Bin\makensis.exe /DWEASEL_VERSION=%WEASEL_VERSION% /DWEASEL_BUILD=%WEASEL_BUILD% /DPRODUCT_VERSION=%PRODUCT_VERSION% output\install.nsi
if errorlevel 1 (
    echo ERROR: NSIS failed
    exit /b 1
)

echo.
echo === BUILD COMPLETE ===
dir output\archives\*.exe
endlocal
