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

if not defined MINGW_BIN (
  for %%P in (
    "C:\Qt\Tools\mingw1310_64\bin"
    "C:\Qt\Tools\mingw1120_64\bin"
    "C:\Qt\Tools\mingw1410_64\bin"
    "C:\mingw64\bin"
    "C:\msys64\mingw64\bin"
  ) do (
    if not defined MINGW_BIN if exist %%~P\mingw32-make.exe set "MINGW_BIN=%%~P"
  )
)
if not defined MINGW_BIN (
  for /f "delims=" %%P in ('where mingw32-make.exe 2^>nul') do (
    if not defined MINGW_BIN set "MINGW_BIN=%%~dpP"
  )
)

set "PATH=%QT_DIR%\bin;%MINGW_BIN%;%PATH%"

if not exist "%QT_DIR%\bin\qmake.exe" (
  echo [ERROR] Qt 6.8 not found. Set QT_DIR to your Qt kit directory ^(the one containing bin\qmake.exe^).
  echo         Example: set QT_DIR=C:\Qt\6.8.4\mingw_64
  exit /b 1
)
if not exist "%MINGW_BIN%\mingw32-make.exe" (
  echo [ERROR] mingw32-make not found. Set MINGW_BIN accordingly.
  echo         Example: set MINGW_BIN=C:\Qt\Tools\mingw1310_64\bin
  exit /b 1
)

echo [0/3] QT_DIR=%QT_DIR%
echo       MINGW_BIN=%MINGW_BIN%

echo [1/3] qmake...
pushd "%ROOT%"
"%QT_DIR%\bin\qmake.exe" DosGameLauncher.pro
if errorlevel 1 (popd & exit /b 1)

echo [2/3] mingw32-make...
"%MINGW_BIN%\mingw32-make.exe" -j4
if errorlevel 1 (popd & exit /b 1)
popd

echo [3/3] Deploy to dist_qmake...
set "DIST=%ROOT%\dist_qmake"
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%DIST%"
copy /y "%ROOT%\build_qmake\DosGameLauncher.exe" "%DIST%\DosGameLauncher.exe" >nul
"%QT_DIR%\bin\windeployqt.exe" --release --no-translations --no-system-d3d-compiler --no-opengl-sw --no-compiler-runtime "%DIST%\DosGameLauncher.exe"
if errorlevel 1 exit /b 1
echo Done: %DIST%
endlocal
