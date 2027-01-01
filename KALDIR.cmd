@echo off
chcp 65001 >nul
setlocal EnableExtensions

echo ========================================================
echo   Leonida Garages v1.1.0 - Kaldirma (Uninstall)
echo ========================================================
echo.

set "VODKA_DIR=%LOCALAPPDATA%\VODKA"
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

if exist "%VODKA_DIR%\plugins\Garaj28Unlock.asi" (
    del /f /q "%VODKA_DIR%\plugins\Garaj28Unlock.asi"
    echo [OK] Silindi: plugins\Garaj28Unlock.asi
) else (
    echo [-] Zaten yok: plugins\Garaj28Unlock.asi
)

if exist "%VODKA_DIR%\scripts\leonida_garages.luau" (
    del /f /q "%VODKA_DIR%\scripts\leonida_garages.luau"
    echo [OK] Silindi: scripts\leonida_garages.luau
) else (
    echo [-] Zaten yok: scripts\leonida_garages.luau
)

if exist "%VODKA_DIR%\mods\loose\leonida-garages" (
    rmdir /s /q "%VODKA_DIR%\mods\loose\leonida-garages"
    echo [OK] Silindi: mods\loose\leonida-garages
) else (
    echo [-] Zaten yok: mods\loose\leonida-garages
)

echo.
echo ========================================================
echo   Leonida Garages basariyla kaldirildi.
echo ========================================================
pause
exit /b 0