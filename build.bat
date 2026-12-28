@echo off
setlocal
chcp 65001 >nul
set "ROOT=%~dp0"
set "ROOT=%ROOT:~0,-1%"

rem ============================================================================
rem Tool discovery: environment variables take priority, then common install
rem locations are probed, then PATH. Override any of them when needed, e.g.:
rem   set QT_DIR=C:\Qt\6.8.4\mingw_64
rem   set MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin
rem   set CMAKE_BIN=C:\Program Files\CMake\bin
rem ============================================================================

if not defined QT_DIR if defined CMAKE_PREFIX_PATH set "QT_DIR=%CMAKE_PREFIX_PATH%"
if not defined QT_DIR (
  for %%P in (
    "C:\Qt\6.8.4\mingw_64"
    "C:\Qt\6.8.3\mingw_64"
    "C:\Qt\6.8.2\mingw_64"
    "C:\Qt\6.8.1\mingw_64"
    "C:\Qt\6.8.0\mingw_64"
  ) do (
    if not defined QT_DIR if exist %%~P\bin\qmake.exe set "QT_DIR=%%~P"
  )
)
if not defined QT_DIR (
  for /f "delims=" %%P in ('where qmake.exe 2^>nul') do (
    if not defined QT_DIR for %%D in ("%%~dpP..") do set "QT_DIR=%%~fD"
  )
)

rem Prefer the MinGW toolchain bundled with the detected Qt kit (standard Qt layout:
rem <QtRoot>\<version>\mingw_64 -> <QtRoot>\Tools\mingw1310_64\bin), to avoid CRT
rem mismatch with the runner's preinstalled C:\mingw64\bin.
if not defined MINGW_BIN if defined QT_DIR (
  for %%P in (
    "%QT_DIR%\..\..\Tools\mingw1310_64\bin"
    "%QT_DIR%\..\..\Tools\mingw1120_64\bin"
  ) do (
    if not defined MINGW_BIN if exist %%~P\g++.exe set "MINGW_BIN=%%~fP"
  )
)
if not defined MINGW_BIN (
  for %%P in (
    "C:\Qt\Tools\mingw1310_64\bin"
    "C:\Qt\Tools\mingw1120_64\bin"
    "C:\Qt\Tools\mingw1410_64\bin"
    "C:\mingw64\bin"
    "C:\msys64\mingw64\bin"
  ) do (
    if not defined MINGW_BIN if exist %%~P\g++.exe set "MINGW_BIN=%%~P"
  )
)
if not defined MINGW_BIN (
  for /f "delims=" %%P in ('where g++.exe 2^>nul') do (
    if not defined MINGW_BIN set "MINGW_BIN=%%~dpP"
  )
)

if not defined CMAKE_BIN (
  for %%P in (
    "C:\Program Files\CMake\bin"
    "C:\Qt\Tools\CMake_64\bin"
  ) do (
    if not defined CMAKE_BIN if exist %%~P\cmake.exe set "CMAKE_BIN=%%~P"
  )
)
if not defined CMAKE_BIN (
  for /f "delims=" %%P in ('where cmake.exe 2^>nul') do (
    if not defined CMAKE_BIN set "CMAKE_BIN=%%~dpP"
  )
)

set "PATH=%QT_DIR%\bin;%MINGW_BIN%;%CMAKE_BIN%;%PATH%"

if not exist "%QT_DIR%\bin\windeployqt.exe" (
  echo [ERROR] Qt 6.8 not found. Set QT_DIR to your Qt kit directory ^(the one containing bin\qmake.exe^).
  echo         Example: set QT_DIR=C:\Qt\6.8.4\mingw_64
  exit /b 1
)
if not exist "%MINGW_BIN%\g++.exe" (
  echo [ERROR] MinGW g++ not found. Set MINGW_BIN accordingly.
  echo         Example: set MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin
  exit /b 1
)

set "NINJA_ARG="
if exist "%CMAKE_BIN%\ninja.exe" (
  set "NINJA_ARG=-DCMAKE_MAKE_PROGRAM=%CMAKE_BIN%\ninja.exe"
) else (
  where ninja.exe >nul 2>&1
  if not errorlevel 1 set "NINJA_ARG=-DCMAKE_MAKE_PROGRAM=ninja.exe"
)
if not defined NINJA_ARG (
  echo [ERROR] Ninja not found. Install Ninja and add it to PATH, or set CMAKE_BIN to its directory.
  exit /b 1
)

echo [0/3] QT_DIR=%QT_DIR%
echo       MINGW_BIN=%MINGW_BIN%
echo       CMAKE_BIN=%CMAKE_BIN%

echo [1/3] CMake configure...
cmake -S "%ROOT%" -B "%ROOT%\build" -G Ninja -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
  -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ ^
  %NINJA_ARG%
if errorlevel 1 exit /b 1

echo [2/3] Build...
cmake --build "%ROOT%\build"
if errorlevel 1 exit /b 1

echo [3/3] Deploy...
set "DIST=%ROOT%\dist\DosGameLauncher"
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%"
copy /y "%ROOT%\build\DosGameLauncher.exe" "%DIST%\DosGameLauncher.exe" >nul
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "%DIST%\DosGameLauncher.exe"
if errorlevel 1 exit /b 1
echo Done: %DIST%
endlocal
