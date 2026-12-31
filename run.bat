@echo off
setlocal

set "ROOT=%~dp0"
if defined PV_QT_DIR (set "QT_BIN=%PV_QT_DIR%\bin") else (set "QT_BIN=E:\Tools\Frameworks\Qt\6.12.1\msvc2022_64\bin")
set "APP_EXE=%ROOT%out\build\bin\PrismView.exe"

echo === Checking for running PrismView instance ===
taskkill /F /IM PrismView.exe >nul 2>&1

echo === Rebuilding PrismView ===
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%scripts\PowerShell\build.ps1"
if errorlevel 1 (
    echo.
    echo [ERROR] Build failed. See messages above.
    set /p "=Press Enter to close this window..."
    exit /b 1
)

if not exist "%APP_EXE%" (
    echo [ERROR] Executable not found: %APP_EXE%
    set /p "=Press Enter to close this window..."
    exit /b 1
)

echo === Launching PrismView ===
set "PATH=%QT_BIN%;%PATH%"
start "" "%APP_EXE%" %*

echo.
set /p "=Press Enter to close this window..."
endlocal
