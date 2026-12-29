@echo off
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul 2>&1
title Leonida Garages v1.0.2 - Kaldirma Araci

set "AUTO_YES=0"
set "ARG_TARGET="

if not "%~1"=="" (
    if /I "%~1"=="/Y" (
        set "AUTO_YES=1"
    ) else (
        set "ARG_TARGET=%~1"
    )
)
if /I "%~2"=="/Y" set "AUTO_YES=1"

echo ================================================================
echo   LEONIDA GARAGES v1.0.2 [VODKA / VISE] - KALDIRMA ARACI
echo ================================================================
echo.

set "GAME_RUNNING=0"
tasklist /FI "IMAGENAME eq game_scarlett_master.exe" 2>nul | find /I "game_scarlett_master.exe" >nul && set "GAME_RUNNING=1"
tasklist /FI "IMAGENAME eq vodka.exe" 2>nul | find /I "vodka.exe" >nul && set "GAME_RUNNING=1"
if "%GAME_RUNNING%"=="1" (
    echo [UYARI] GTA VI / VODKA su anda acik gorunuyor.
    echo         Dosyalarin tamamen silinmesi icin once oyunu kapatmaniz onerilir.
    echo.
)

set "DEFAULT_VODKA=%LOCALAPPDATA%\VODKA"
if not "%ARG_TARGET%"=="" (
    set "VODKA_DIR=%ARG_TARGET%"
) else (
    set "VODKA_DIR=%DEFAULT_VODKA%"
)

if "%AUTO_YES%"=="0" (
    echo Kaldirilacak VODKA / Runner klasorunu onaylamak icin ENTER tusuna basin,
    echo veya farkli bir klasor yolu girin:
    set "USER_DIR="
    set /p "USER_DIR=Hedef klasor [!VODKA_DIR!]: "
    if not "!USER_DIR!"=="" set "VODKA_DIR=!USER_DIR!"
)

set "VODKA_DIR=%VODKA_DIR:"=%"
if "%VODKA_DIR:~-1%"=="\" set "VODKA_DIR=%VODKA_DIR:~0,-1%"

if not exist "%VODKA_DIR%" (
    echo [HATA] Klasor bulunamadi: !VODKA_DIR!
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo.
echo Yalnizca Ocean Beach Garage mod dosyalari silinecektir
echo [VISE altyapisi, diger modlariniz, kayitlariniz ve ana oyun dosyalari korunur]:
echo   - %VODKA_DIR%\plugins\Garaj28Unlock.asi
echo   - %VODKA_DIR%\scripts\ocean_beach_garage.luau
echo   - %VODKA_DIR%\mods\loose\oceanbeach-garaj\
echo.

if "%AUTO_YES%"=="0" (
    set /p "CONFIRM=Kaldirma islemini onayliyor musunuz? [E/H] [E]: "
    if /I "!CONFIRM!"=="H" (
        echo Islem iptal edildi.
        pause
        exit /b 0
    )
)

set "HAD_ERROR=0"

if exist "%VODKA_DIR%\plugins\Garaj28Unlock.asi" (
    del /F /Q "%VODKA_DIR%\plugins\Garaj28Unlock.asi"
    if exist "%VODKA_DIR%\plugins\Garaj28Unlock.asi" (
        echo [HATA] Garaj28Unlock.asi silinemedi. Oyun aciksa kapatip tekrar deneyin.
        set "HAD_ERROR=1"
    ) else (
        echo [SILINDI] plugins\Garaj28Unlock.asi
    )
) else (
    echo [YOK]     plugins\Garaj28Unlock.asi
)

if exist "%VODKA_DIR%\scripts\ocean_beach_garage.luau" (
    del /F /Q "%VODKA_DIR%\scripts\ocean_beach_garage.luau"
    if exist "%VODKA_DIR%\scripts\ocean_beach_garage.luau" (
        echo [HATA] ocean_beach_garage.luau silinemedi. Oyun aciksa kapatip tekrar deneyin.
        set "HAD_ERROR=1"
    ) else (
        echo [SILINDI] scripts\ocean_beach_garage.luau
    )
) else (
    echo [YOK]     scripts\ocean_beach_garage.luau
)

if exist "%VODKA_DIR%\scripts\garaj28_teshis.luau" (
    del /F /Q "%VODKA_DIR%\scripts\garaj28_teshis.luau"
    echo [SILINDI] scripts\garaj28_teshis.luau [eski surum]
)

if exist "%VODKA_DIR%\mods\loose\oceanbeach-garaj" (
    rmdir /S /Q "%VODKA_DIR%\mods\loose\oceanbeach-garaj"
    if exist "%VODKA_DIR%\mods\loose\oceanbeach-garaj" (
        echo [HATA] mods\loose\oceanbeach-garaj silinemedi. Oyun aciksa kapatip tekrar deneyin.
        set "HAD_ERROR=1"
    ) else (
        echo [SILINDI] mods\loose\oceanbeach-garaj\
    )
) else (
    echo [YOK]     mods\loose\oceanbeach-garaj\
)

echo.
if "%HAD_ERROR%"=="1" (
    echo [UYARI] Bazi dosyalar silinemedi. Oyunun kapali oldugundan emin olup tekrar deneyin.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo ================================================================
echo   [BASARILI] Leonida Garages v1.0.2 tamamen kaldirildi.
echo   Not: VISE altyapisi diger modlariniz icin korundu.
echo        VISE'i de kaldirmak isterseniz resmi VISE kurucusundaki [Install-VISE.cmd]
echo        [2] Uninstall VISE secenegini kullanabilirsiniz:
echo        https://github.com/letilav0/VISE/releases/latest
echo ================================================================
echo.
if "%AUTO_YES%"=="0" pause
exit /b 0
