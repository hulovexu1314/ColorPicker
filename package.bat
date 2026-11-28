@echo off
setlocal
chcp 65001 >nul

rem Defaults for the Qt 6.11.1 LLVM-MinGW installation on this PC.
if not defined QT_ROOT set "QT_ROOT=D:\qt\6.11.1\llvm-mingw_64"
if not defined QT_TOOLS set "QT_TOOLS=D:\qt\Tools"
if not defined LLVM_ROOT set "LLVM_ROOT=%QT_TOOLS%\llvm-mingw1706_64"
set "CMAKE_EXE=%QT_TOOLS%\CMake_64\bin\cmake.exe"
set "NINJA_EXE=%QT_TOOLS%\Ninja\ninja.exe"
set "LLVM_BIN=%LLVM_ROOT%\bin"

if not exist "%QT_ROOT%\bin\Qt6Widgets.dll" (
    echo Qt not found: "%QT_ROOT%"
    echo Set QT_ROOT to the installed Qt 6.11.1 llvm-mingw_64 directory and try again.
    pause
    exit /b 1
)
if not exist "%LLVM_ROOT%\bin\clang++.exe" (
    echo LLVM-MinGW compiler not found: "%LLVM_ROOT%"
    pause
    exit /b 1
)
if not exist "%CMAKE_EXE%" (
    echo CMake not found: "%CMAKE_EXE"
    pause
    exit /b 1
)
if not exist "%NINJA_EXE%" (
    echo Ninja not found: "%NINJA_EXE%"
    pause
    exit /b 1
)
rem Pick an unused drive letter to keep tools on an ASCII path despite the Chinese folder name.
set "MAP_DRIVE="
for %%D in (Z Y X W V U T S R Q P) do if not defined MAP_DRIVE if not exist %%D:\ set "MAP_DRIVE=%%D:"
if not defined MAP_DRIVE goto failed_without_drive
set "MAP_ROOT=%MAP_DRIVE%"
set "BUILD_DIR=%MAP_DRIVE%\build"
set "APP_DIR=%MAP_DRIVE%\dist\ColorPicker"
set "ZIP_FILE=%MAP_DRIVE%\dist\ColorPicker-win64.zip"
subst %MAP_DRIVE% "%~dp0"
if errorlevel 1 goto failed_without_drive
set "PATH=%QT_ROOT%\bin;%LLVM_BIN%;%PATH%"
cd /d %MAP_DRIVE%\

echo [1/4] Configuring Qt project...
"%CMAKE_EXE%" -S %MAP_DRIVE%\ -B "%BUILD_DIR%" -G Ninja ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_CXX_COMPILER="%LLVM_ROOT%\bin\clang++.exe" ^
  -DCMAKE_MAKE_PROGRAM="%NINJA_EXE%" ^
  -DCMAKE_PREFIX_PATH="%QT_ROOT%"
if errorlevel 1 goto failed

echo [2/4] Building ColorPicker.exe...
"%CMAKE_EXE%" --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 goto failed

echo [3/4] Copying Qt DLLs, plugins, and compiler runtime...
if not exist "%APP_DIR%" mkdir "%APP_DIR%"
copy /Y "%BUILD_DIR%\ColorPicker.exe" "%APP_DIR%\ColorPicker.exe" >nul
if errorlevel 1 goto failed
if not exist "%APP_DIR%\platforms" mkdir "%APP_DIR%\platforms"
for %%F in (Qt6Core.dll Qt6Gui.dll Qt6Widgets.dll libc++.dll libunwind.dll) do (
  if not exist "%QT_ROOT%\bin\%%F" (
    echo Required runtime DLL not found: "%QT_ROOT%\bin\%%F"
    goto failed
  )
  copy /Y "%QT_ROOT%\bin\%%F" "%APP_DIR%\%%F" >nul
  if errorlevel 1 goto failed
)
if not exist "%QT_ROOT%\plugins\platforms\qwindows.dll" (
  echo Qt Windows platform plugin not found.
  goto failed
)
copy /Y "%QT_ROOT%\plugins\platforms\qwindows.dll" "%APP_DIR%\platforms\qwindows.dll" >nul
if errorlevel 1 goto failed
(
  echo [Paths]
  echo Prefix=.
  echo Plugins=.
) > "%APP_DIR%\qt.conf"

echo [4/4] Creating portable ZIP...
powershell.exe -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%APP_DIR%\*' -DestinationPath '%ZIP_FILE%' -Force"
if errorlevel 1 goto failed

echo.
echo Package complete: "%APP_DIR%"
echo ZIP: "%ZIP_FILE%"
echo Run ColorPicker.exe from that folder.
subst %MAP_DRIVE% /D
pause
exit /b 0

:failed
echo.
echo Build or packaging failed. See the messages above.
subst %MAP_DRIVE% /D
pause
exit /b 1

:failed_without_drive
echo.
echo Could not create a temporary drive letter for the project path.
pause
exit /b 1
