@echo off
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul 2>&1
title Leonida Garages v1.0.2 - Otomatik Kurulum

set "SCRIPT_DIR=%~dp0"
set "MOD_SRC=%SCRIPT_DIR%mod_files"
set "VISE_SRC=%SCRIPT_DIR%prerequisites\VISE-1.0.1"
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
echo   LEONIDA GARAGES v1.0.2 [VODKA / VISE] - OTOMATIK KURULUM
echo   Wave 1: Ocean Beach Garage [5-Slot Fiziksel Garaj]
echo ================================================================
echo.

REM 1) ZIP icinden dogrudan calistirma kontrolu
if not exist "%MOD_SRC%\plugins\Garaj28Unlock.asi" (
    echo [HATA] Mod dosyalari bulunamadi.
    echo        Lutfen once .zip arsivini tamamen bir klasore cikarin,
    echo        ardindan cikardiginiz klasorun icindeki KURULUM.cmd dosyasini calistirin.
    echo.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)
if not exist "%MOD_SRC%\scripts\ocean_beach_garage.luau" (
    echo [HATA] ocean_beach_garage.luau eksik. Arsivi eksiksiz cikardiginizdan emin olun.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)
if not exist "%MOD_SRC%\mods\loose\oceanbeach-garaj\story000\levels\americas\script_data.rpf" (
    echo [HATA] Loose mod dosyalari eksik. Arsivi eksiksiz cikardiginizdan emin olun.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

REM 2) Oyun acik mi kontrol et
set "GAME_RUNNING=0"
tasklist /FI "IMAGENAME eq game_scarlett_master.exe" 2>nul | find /I "game_scarlett_master.exe" >nul && set "GAME_RUNNING=1"
tasklist /FI "IMAGENAME eq vodka.exe" 2>nul | find /I "vodka.exe" >nul && set "GAME_RUNNING=1"
if "%GAME_RUNNING%"=="1" (
    echo [UYARI] GTA VI / VODKA su anda acik gorunuyor.
    echo         Kurulumun sorunsuz tamamlanmasi icin lutfen once oyunu kapatin.
    echo.
    if "%AUTO_YES%"=="0" (
        set /p "CONT_RUN=Yine de devam etmek istiyor musunuz? [E/H] [H]: "
        if /I not "!CONT_RUN!"=="E" (
            echo Kurulum iptal edildi.
            pause
            exit /b 0
        )
    )
)

REM 3) Runner [VODKA vb.] klasorunu belirle
set "DEFAULT_VODKA=%LOCALAPPDATA%\VODKA"
if not "%ARG_TARGET%"=="" (
    set "VODKA_DIR=%ARG_TARGET%"
) else (
    set "VODKA_DIR=%DEFAULT_VODKA%"
)

if "%AUTO_YES%"=="0" (
    if exist "%VODKA_DIR%" (
        echo [OK] Runner [VODKA] klasoru otomatik algilandi:
        echo      %VODKA_DIR%
    ) else (
        echo [BILGI] Varsayilan VODKA klasoru bulunamadi:
        echo         %VODKA_DIR%
    )
    echo.
    echo Varsayilan klasore kurmak icin dogrudan ENTER tusuna basin,
    echo veya farkli bir VODKA / Runner klasoru yolunu yapistirip ENTER tusuna basin:
    set "USER_DIR="
    set /p "USER_DIR=Hedef klasor [%VODKA_DIR%]: "
    if not "!USER_DIR!"=="" set "VODKA_DIR=!USER_DIR!"
)

REM Tirnak ve sondaki ters egik cizgiyi temizle
set "VODKA_DIR=%VODKA_DIR:"=%"
if "%VODKA_DIR:~-1%"=="\" set "VODKA_DIR=%VODKA_DIR:~0,-1%"

if "%VODKA_DIR%"=="" (
    echo [HATA] Gecerli bir hedef klasor belirtilmedi.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

if not exist "%VODKA_DIR%" (
    echo [HATA] Belirtilen klasor bulunamadi: %VODKA_DIR%
    echo        Once VODKA [veya GTA VI runner] kurulumunun yapildigindan emin olun.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo.
echo Hedef klasor: "%VODKA_DIR%"

REM 4) Akilli VISE bilesen kontrolu [mevcut VISE varsa dokunmaz, eksikse paketteki VISE 1.0.1'i kurar]
set "MISSING_VISE=0"
if not exist "%VODKA_DIR%\vise_core.dll" (
    echo [EKSIK] vise_core.dll
    set "MISSING_VISE=1"
)
if not exist "%VODKA_DIR%\profiles\1.0.2.1.json" (
    echo [EKSIK] profiles\1.0.2.1.json
    set "MISSING_VISE=1"
)
if not exist "%VODKA_DIR%\profiles\natives.1.0.2.1.json" (
    echo [EKSIK] profiles\natives.1.0.2.1.json
    set "MISSING_VISE=1"
)
if not exist "%VODKA_DIR%\plugins\vise-vfs.asi" (
    echo [EKSIK] plugins\vise-vfs.asi
    set "MISSING_VISE=1"
)
if not exist "%VODKA_DIR%\plugins\vise-luau.asi" (
    echo [EKSIK] plugins\vise-luau.asi
    set "MISSING_VISE=1"
)

set "VISE_READY=1"
if "%MISSING_VISE%"=="0" (
    echo [OK] VISE altyapisi kurulu gorunuyor [mevcut VISE surumunuze dokunulmaz].
    goto :AFTER_VISE_CHECK
)

set "VISE_READY=0"
echo.
echo [BILGI] Hedef klasorde VISE altyapisi eksik veya kurulu degil.
echo         Bu modun calismasi icin VISE [vise_core.dll, vise-vfs.asi, vise-luau.asi] gereklidir.

if not exist "%VISE_SRC%\Install-VISE.cmd" (
    echo [UYARI] Pakette prerequisites\VISE-1.0.1\Install-VISE.cmd bulunamadi.
    echo         VISE altyapisini ayrica kurmaniz gerekir.
    goto :ASK_CONTINUE_NO_VISE
)

echo         Gerekli VISE 1.0.1 paketi bu arsivin icinde hazir olarak bulunmaktadir.
echo.
set "DO_INSTALL_VISE=E"
if "%AUTO_YES%"=="0" (
    set /p "DO_INSTALL_VISE=Paketteki VISE 1.0.1 altyapisi otomatik olarak kurulsun mu? [E/H] [E]: "
)
if /I "!DO_INSTALL_VISE!"=="H" goto :ASK_CONTINUE_NO_VISE

echo.
echo [VISE] Paketteki VISE 1.0.1 kurucusu baslatiliyor...
call "%VISE_SRC%\Install-VISE.cmd" /install "%VODKA_DIR%" -Menu vise
if errorlevel 1 (
    echo.
    echo [UYARI] VISE otomatik kurulumu tamamlanamadi [kod=%ERRORLEVEL%].
    echo         Farkli bir runner yapisindaysaniz prerequisites\VISE-1.0.1\Install-VISE.cmd
    echo         dosyasini dogrudan calistirarak VISE kurulumunu manuel yapabilirsiniz.
    goto :ASK_CONTINUE_NO_VISE
)

REM VISE kurulumunu yeniden dogrula
set "VISE_POST_OK=1"
if not exist "%VODKA_DIR%\vise_core.dll" set "VISE_POST_OK=0"
if not exist "%VODKA_DIR%\plugins\vise-vfs.asi" set "VISE_POST_OK=0"
if not exist "%VODKA_DIR%\plugins\vise-luau.asi" set "VISE_POST_OK=0"
if not exist "%VODKA_DIR%\profiles\1.0.2.1.json" set "VISE_POST_OK=0"
if not exist "%VODKA_DIR%\profiles\natives.1.0.2.1.json" set "VISE_POST_OK=0"

if "%VISE_POST_OK%"=="1" (
    set "VISE_READY=1"
    echo.
    echo [OK] VISE 1.0.1 altyapisi basariyla kuruldu.
    goto :AFTER_VISE_CHECK
)

:ASK_CONTINUE_NO_VISE
echo.
echo [UYARI] VISE kurulu olmadan mod dosyalari kopyalanabilir ancak oyun icinde aktif olmaz.
if "%AUTO_YES%"=="0" (
    set /p "CONT_VISE=Yine de mod dosyalarini kopyalamaya devam etmek istiyor musunuz? [E/H] [E]: "
    if /I "!CONT_VISE!"=="H" (
        echo Kurulum iptal edildi.
        pause
        exit /b 0
    )
)

:AFTER_VISE_CHECK

REM 5) Baska loose modlarla cakisma kontrolu
set "CONFLICT_FOUND=0"
if exist "%VODKA_DIR%\mods\loose" (
    for /D %%M in ("%VODKA_DIR%\mods\loose\*") do (
        if /I not "%%~nxM"=="oceanbeach-garaj" (
            for %%F in (
                "story000\data\itemdatabase\catalog_awards_sp.rpf"
                "story000\data\itemdatabase\catalog_price_sp.rpf"
                "story000\data\itemdatabase\catalog_sp.rpf"
                "story000\data\itemdatabase\catalog_unlocks_sp.zmt"
                "story000\levels\americas\script_data.rpf"
                "story000\levels\americas\systems_gamemode_data\systems_gamemode_story000_data.rpf"
            ) do (
                if exist "%%~fM\%%~F" (
                    if "!CONFLICT_FOUND!"=="0" (
                        echo.
                        echo [UYARI] Asagidaki baska loose modlar ayni story000 dosyasini degistiriyor:
                    )
                    set "CONFLICT_FOUND=1"
                    echo         - %%~nxM\%%~F
                )
            )
        )
    )
)
if "%CONFLICT_FOUND%"=="1" (
    echo         Not: vise-vfs ayni dosya icin yalnizca tek bir loose override yukler.
    echo         Cakisan mod varsa Ocean Beach Garage duzgun calismayabilir.
    echo.
)

REM 6) Hedef klasorleri hazirla
if not exist "%VODKA_DIR%\plugins" mkdir "%VODKA_DIR%\plugins"
if not exist "%VODKA_DIR%\scripts" mkdir "%VODKA_DIR%\scripts"
if not exist "%VODKA_DIR%\mods\loose" mkdir "%VODKA_DIR%\mods\loose"

REM 7) Eski gelistirme surumunden kalan artik dosyalar varsa temizle
if exist "%VODKA_DIR%\scripts\garaj28_teshis.luau" (
    echo [BILGI] Eski gelistirme betigi temizleniyor: scripts\garaj28_teshis.luau
    del /F /Q "%VODKA_DIR%\scripts\garaj28_teshis.luau" >nul 2>&1
)
if exist "%VODKA_DIR%\mods\loose\oceanbeach-garaj" (
    echo [BILGI] Mevcut oceanbeach-garaj klasoru guncelleniyor...
    rmdir /S /Q "%VODKA_DIR%\mods\loose\oceanbeach-garaj"
    if exist "%VODKA_DIR%\mods\loose\oceanbeach-garaj" (
        echo [HATA] Eski oceanbeach-garaj klasoru silinemedi. Oyun acik olabilir.
        if "%AUTO_YES%"=="0" pause
        exit /b 1
    )
)

REM 8) Mod dosyalarini kopyala
echo.
echo [1/3] Eklenti kopyalaniyor: plugins\Garaj28Unlock.asi
copy /Y "%MOD_SRC%\plugins\Garaj28Unlock.asi" "%VODKA_DIR%\plugins\Garaj28Unlock.asi" >nul
if errorlevel 1 (
    echo [HATA] Garaj28Unlock.asi kopyalanamadi. Oyun aciksa kapatip tekrar deneyin.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo [2/3] Luau betigi kopyalaniyor: scripts\ocean_beach_garage.luau
copy /Y "%MOD_SRC%\scripts\ocean_beach_garage.luau" "%VODKA_DIR%\scripts\ocean_beach_garage.luau" >nul
if errorlevel 1 (
    echo [HATA] ocean_beach_garage.luau kopyalanamadi.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo [3/3] Loose override dosyalari kopyalaniyor [6 dosya, ~19.6 MB]...
robocopy "%MOD_SRC%\mods\loose\oceanbeach-garaj" "%VODKA_DIR%\mods\loose\oceanbeach-garaj" /E /NFL /NDL /NJH /NJS /NP >nul
if errorlevel 8 (
    echo [HATA] Loose mod dosyalari kopyalanirken hata olustu.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

REM 9) Kurulum dogrulama
set "VERIFY_OK=1"
for %%F in (
    "plugins\Garaj28Unlock.asi"
    "scripts\ocean_beach_garage.luau"
    "mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_awards_sp.rpf"
    "mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_price_sp.rpf"
    "mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_sp.rpf"
    "mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_unlocks_sp.zmt"
    "mods\loose\oceanbeach-garaj\story000\levels\americas\script_data.rpf"
    "mods\loose\oceanbeach-garaj\story000\levels\americas\systems_gamemode_data\systems_gamemode_story000_data.rpf"
) do (
    if not exist "%VODKA_DIR%\%%~F" (
        echo [HATA] Dogrulama basarisiz, eksik dosya: %%~F
        set "VERIFY_OK=0"
    )
)

if "%VERIFY_OK%"=="0" (
    echo.
    echo [HATA] Kurulum eksik kaldi. Lutfen SETUP_GUIDE.md icindeki manuel adimlari izleyin.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo.
echo ================================================================
echo   [BASARILI] Leonida Garages v1.0.2 [Ocean Beach Garage] kuruldu.
echo ================================================================
echo   Kurulan konum : %VODKA_DIR%
echo   - plugins\Garaj28Unlock.asi
echo   - scripts\ocean_beach_garage.luau
echo   - mods\loose\oceanbeach-garaj\ [6 loose override dosyasi]
if "%VISE_READY%"=="1" (
    echo   - VISE altyapisi : HAZIR
) else (
    echo   - VISE altyapisi : EKSIK [prerequisites\VISE-1.0.1\Install-VISE.cmd ile kurun]
)
echo.
echo   Oyunu VODKA uzerinden baslatin. Ocean Beach Garage, telefonun
echo   Emlak [Real Estate] uygulamasindan satin alinabilir ve 5 araca
echo   kadar yerel kayit uyumlu park alani sunar.
echo   Yalnizca modu kaldirmak icin KALDIR.cmd dosyasini calistirabilirsiniz.
echo ================================================================
echo.
if "%AUTO_YES%"=="0" pause
exit /b 0
