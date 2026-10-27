@echo off
rem Build Boost static libs needed by Weasel (x64 + Win32)
rem Run this after extracting boost_1_84_0.7z into deps/
rem
rem Every path is resolved from this script's own location or autodetected, so
rem the tree can be checked out to any drive without editing this file.
rem
rem Optional first argument:
rem   clean   wipe <boost root>\stage\lib before rebuilding. Do that when stale
rem           libs carry the wrong name (e.g. only -mt-sgd- debug variants are
rem           present) and the linker keeps failing on a Release build.

setlocal

set SCRIPT_DIR=%~dp0

rem --- locate the Visual Studio developer command environment ---
if defined VS_INSTALL_DIR goto find_devcmd
set VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe
if not exist "%VSWHERE%" goto no_vs
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set VS_INSTALL_DIR=%%I
if defined VS_INSTALL_DIR goto find_devcmd

:no_vs
echo ERROR: could not locate a Visual Studio with the C++ toolchain.
echo        Either install Visual Studio with the C++ workload, or set
echo        VS_INSTALL_DIR to the folder holding Common7\Tools\VsDevCmd.bat
echo        (that folder is the same one for a full IDE and for Build Tools).
exit /b 1

:find_devcmd
if exist "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" goto have_devcmd
echo ERROR: VsDevCmd.bat not found under VS_INSTALL_DIR=%VS_INSTALL_DIR%
exit /b 1

:have_devcmd
echo Using Visual Studio at: %VS_INSTALL_DIR%
call "%VS_INSTALL_DIR%\Common7\Tools\VsDevCmd.bat" -arch=amd64 -host_arch=amd64 -no_logo

rem --- locate Boost: an existing BOOST_ROOT wins, else the deps folder here ---
if defined BOOST_ROOT goto have_boost_root
set BOOST_ROOT=%SCRIPT_DIR%deps\boost_1_84_0
:have_boost_root

if exist "%BOOST_ROOT%\bootstrap.bat" goto have_boost
echo ERROR: %BOOST_ROOT% has no bootstrap.bat - extract the Boost archive first.
exit /b 1

:have_boost
if /i not "%~1"=="clean" goto skip_clean
if exist "%BOOST_ROOT%\stage\lib" rmdir /s /q "%BOOST_ROOT%\stage\lib"
:skip_clean

cd /d "%BOOST_ROOT%"

if not exist b2.exe (
    echo Bootstrapping b2...
    call .\bootstrap.bat
    if errorlevel 1 (
        echo ERROR: bootstrap failed
        exit /b 1
    )
)

rem WeaselIPC reads boost wide-char archives (boost::archive::text_wiarchive) and
rem includes boost/thread.hpp, so the headers auto-link boost_serialization,
rem boost_wserialization, boost_thread, boost_chrono and boost_atomic. Those five
rem are named explicitly below because "compile passes, link fails" is otherwise
rem a very confusing first reaction.
set BJAM_OPTIONS_COMMON=-j%NUMBER_OF_PROCESSORS% --with-filesystem --with-json --with-locale --with-regex --with-serialization --with-wserialization --with-thread --with-chrono --with-atomic --with-system define=BOOST_USE_WINAPI_VERSION=0x0603 toolset=msvc-14.3 link=static runtime-link=static --build-type=complete

echo.
echo ========================================
echo Building Boost x64 (address-model=64)
echo ========================================
b2 %BJAM_OPTIONS_COMMON% architecture=x86 address-model=64 stage
if errorlevel 1 (
    echo ERROR: Boost x64 build failed
    exit /b 1
)

echo.
echo ========================================
echo Building Boost Win32 (address-model=32)
echo ========================================
b2 %BJAM_OPTIONS_COMMON% architecture=x86 address-model=32 stage
if errorlevel 1 (
    echo ERROR: Boost x86 build failed
    exit /b 1
)

echo.
echo ========================================
echo Boost build complete!
echo ========================================
