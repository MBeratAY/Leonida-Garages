@echo off
chcp 65001 >nul
setlocal EnableExtensions

echo ========================================================
echo   Leonida Garages v1.1.0 (Clean) - Yerel Yama Kurulumu
echo ========================================================
echo.

set "SRC_DIR=%~dp0"
set "VODKA_DIR=%LOCALAPPDATA%\VODKA"

where node >nul 2>&1
if errorlevel 1 (
    echo [HATA] Node.js bulunamadi! Lutfen once https://nodejs.org adresinden Node.js kurun.
    pause
    exit /b 1
)

if not exist "%VODKA_DIR%" (
    echo [UYARI] Varsayilan VODKA klasoru bulunamadi: %VODKA_DIR%
    set /p "VODKA_DIR=VODKA klasor yolunu yapistirip Enter'a basin: "
)
if not exist "%VODKA_DIR%" (
    echo [HATA] VODKA klasoru bulunamadi. Islem iptal edildi.
    pause
    exit /b 1
)

tasklist /FI "IMAGENAME eq game_scarlett_master.exe" 2>nul | find /I "game_scarlett_master.exe" >nul
if not errorlevel 1 (
    echo [HATA] GTA VI su an acik gorunuyor. Lutfen once oyunu kapatin.
    pause
    exit /b 1
)

echo [0/4] VISE kurulumu kontrol ediliyor...
powershell -NoProfile -ExecutionPolicy Bypass -File "%SRC_DIR%tools\ensure_vise.ps1" "%VODKA_DIR%"
if errorlevel 1 (
    echo [HATA] Otomatik VISE kurulumu basarisiz oldu.
    pause
    exit /b 1
)

node "%SRC_DIR%tools\install_clean.js" "%VODKA_DIR%"
if errorlevel 1 (
    echo.
    echo [HATA] Kurulum tamamlanamadi. Yukaridaki hata mesajini kontrol edin.
    pause
    exit /b 1
)

echo.
pause
exit /b 0
