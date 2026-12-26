@echo off
setlocal

set "ROOT=%~dp0"
set "MINGW_BIN=D:\Library\Qt6\Tools\mingw1510_64\bin"
set "QT_BIN=D:\Library\Qt6\6.12.1\mingw_64\bin"
set "APP_EXE=%ROOT%build\bin\PrismView.exe"

echo === Checking for running PrismView instance ===
taskkill /F /IM PrismView.exe >nul 2>&1

echo === Rebuilding PrismView ===
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%build.ps1"
if errorlevel 1 (
    echo.
    echo [ERROR] Build failed. See messages above.
    pause
    exit /b 1
)

if not exist "%APP_EXE%" (
    echo [ERROR] Executable not found: %APP_EXE%
    pause
    exit /b 1
)

echo === Launching PrismView ===
set "PATH=%MINGW_BIN%;%QT_BIN%;%PATH%"
start "" "%APP_EXE%" %*

endlocal
