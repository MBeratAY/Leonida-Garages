@echo off
setlocal EnableExtensions EnableDelayedExpansion
chcp 65001 >nul 2>&1
title Leonida Garages v1.0.2 - Otomatik Kurulum

set "SCRIPT_PATH=%~f0"
set "SCRIPT_DIR=%~dp0"
set "MOD_SRC=%SCRIPT_DIR%mod_files"
set "VISE_URL=https://github.com/letilav0/VISE/releases/latest"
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
    if exist "!VODKA_DIR!" (
        echo [OK] Runner [VODKA] klasoru otomatik algilandi:
        echo      !VODKA_DIR!
    ) else (
        echo [BILGI] Varsayilan VODKA klasoru bulunamadi:
        echo         !VODKA_DIR!
    )
    echo.
    echo Varsayilan klasore kurmak icin dogrudan ENTER tusuna basin,
    echo veya farkli bir VODKA / Runner klasoru yolunu yapistirip ENTER tusuna basin:
    set "USER_DIR="
    set /p "USER_DIR=Hedef klasor [!VODKA_DIR!]: "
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
    echo [HATA] Belirtilen klasor bulunamadi: !VODKA_DIR!
    echo        Once VODKA [veya GTA VI runner] kurulumunun yapildigindan emin olun.
    if "%AUTO_YES%"=="0" pause
    exit /b 1
)

echo.
echo Hedef klasor: "%VODKA_DIR%"

REM 4) Akilli VISE kontrolu [varsa dokunmaz, yoksa en guncel resmi VISE surumunu GitHub'dan indirip kurar]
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
echo         Bu modun calismasi icin resmi VISE [vise_core.dll, vise-vfs.asi, vise-luau.asi] gereklidir.
echo         Kaynak: %VISE_URL%
echo.
set "DO_INSTALL_VISE=E"
if "%AUTO_YES%"=="0" (
    set /p "DO_INSTALL_VISE=En guncel resmi VISE surumu GitHub'dan otomatik indirilip kurulsun mu? [E/H] [E]: "
)
if /I "!DO_INSTALL_VISE!"=="H" goto :ASK_CONTINUE_NO_VISE

echo.
echo [VISE] En guncel resmi VISE surumu indiriliyor ve kuruluyor...
set "LG_SCRIPT_PATH=%SCRIPT_PATH%"
set "LG_TARGET_DIR=%VODKA_DIR%"
set "PS_EXE=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if not exist "%PS_EXE%" set "PS_EXE=powershell.exe"
set "PSModulePath="
"%PS_EXE%" -NoProfile -ExecutionPolicy Bypass -Command "$ErrorActionPreference='Stop'; $src=[System.IO.File]::ReadAllText($env:LG_SCRIPT_PATH); $m='REM #__LEONIDA_'+'VISE_PS_START__'; $i=$src.IndexOf($m); if($i -lt 0){throw 'VISE indirici blogu bulunamadi.'}; & ([scriptblock]::Create($src.Substring($i+$m.Length)))"
if errorlevel 1 (
    echo.
    echo [UYARI] Otomatik VISE indirme/kurulumu tamamlanamadi.
    echo         Internet baglantinizi kontrol edin veya resmi VISE paketini manuel indirin:
    echo         %VISE_URL%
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
    echo [OK] En guncel resmi VISE altyapisi basariyla kuruldu.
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
    echo   - VISE altyapisi : EKSIK [%VISE_URL%]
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

REM #__LEONIDA_VISE_PS_START__
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12

$targetDir = $env:LG_TARGET_DIR
if ([string]::IsNullOrWhiteSpace($targetDir) -or -not [IO.Directory]::Exists($targetDir)) {
    Write-Host "[HATA] Gecersiz hedef klasor: $targetDir" -ForegroundColor Red
    exit 1
}

$apiUrl     = 'https://api.github.com/repos/letilav0/VISE/releases/latest'
$latestPage = 'https://github.com/letilav0/VISE/releases/latest'
$ua         = 'Leonida-Garages-Installer/1.0.2'

$tag       = ''
$zipName   = ''
$zipUrl    = ''
$sumsUrl   = ''

try {
    Write-Host '  [VISE] En guncel surum GitHub API uzerinden sorgulaniyor...' -ForegroundColor Cyan
    $headers = @{ 'User-Agent' = $ua; 'Accept' = 'application/vnd.github+json' }
    $rel = Invoke-RestMethod -Uri $apiUrl -Headers $headers -TimeoutSec 25
    $tag = [string]$rel.tag_name
    foreach ($a in $rel.assets) {
        $n = [string]$a.name
        if ($n -match '^VISE-Runner-Bundle-.*-windows-x64\.zip$') {
            $zipName = $n
            $zipUrl  = [string]$a.browser_download_url
        } elseif ($n -eq 'SHA256SUMS.txt') {
            $sumsUrl = [string]$a.browser_download_url
        }
    }
} catch {
    Write-Host '  [VISE] API sorgusu basarisiz, dogrudan releases/latest yonlendirmesi deneniyor...' -ForegroundColor Yellow
}

if ([string]::IsNullOrWhiteSpace($zipUrl)) {
    try {
        $req = [Net.HttpWebRequest]::Create($latestPage)
        $req.UserAgent = $ua
        $req.AllowAutoRedirect = $false
        $req.Timeout = 25000
        $resp = $req.GetResponse()
        $loc = [string]$resp.Headers['Location']
        $resp.Close()
        if ($loc -match '/releases/tag/v?([0-9]+\.[0-9]+\.[0-9]+[^/\s]*)') {
            $ver = $Matches[1]
            $tag = 'v' + $ver
            $zipName = "VISE-Runner-Bundle-$ver-windows-x64.zip"
            $zipUrl  = "https://github.com/letilav0/VISE/releases/download/$tag/$zipName"
            $sumsUrl = "https://github.com/letilav0/VISE/releases/download/$tag/SHA256SUMS.txt"
        }
    } catch {
        Write-Host "  [HATA] En guncel VISE surumu alinamadi: $($_.Exception.Message)" -ForegroundColor Red
        exit 2
    }
}

if ([string]::IsNullOrWhiteSpace($zipUrl)) {
    Write-Host '  [HATA] VISE-Runner-Bundle windows-x64 paketi bulunamadi.' -ForegroundColor Red
    exit 2
}

$tmpDir = Join-Path ([IO.Path]::GetTempPath()) ('leonida_vise_' + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$null = New-Item -ItemType Directory -Path $tmpDir -Force

try {
    $zipPath    = Join-Path $tmpDir $zipName
    $extractDir = Join-Path $tmpDir 'extracted'

    Write-Host "  [VISE] Indiriliyor: $zipName ($tag)..." -ForegroundColor Cyan
    $wc = New-Object System.Net.WebClient
    try {
        $wc.Headers.Add('User-Agent', $ua)
        $wc.DownloadFile($zipUrl, $zipPath)
        if (-not [IO.File]::Exists($zipPath) -or (Get-Item $zipPath).Length -lt 1000000) {
            throw 'Indirilen VISE arsivi eksik veya gecersiz.'
        }

        if (-not [string]::IsNullOrWhiteSpace($sumsUrl)) {
            try {
                $sumsPath = Join-Path $tmpDir 'SHA256SUMS.txt'
                $wc.DownloadFile($sumsUrl, $sumsPath)
                $expected = ''
                foreach ($line in [IO.File]::ReadAllLines($sumsPath)) {
                    if ($line -match '^\s*([0-9a-fA-F]{64})\s+\*?(.+)$') {
                        if ($Matches[2].Trim() -ieq $zipName) {
                            $expected = $Matches[1].ToLowerInvariant()
                            break
                        }
                    }
                }
                if (-not [string]::IsNullOrWhiteSpace($expected)) {
                    $actual = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
                    if ($actual -ne $expected) {
                        throw "SHA-256 dogrulamasi basarisiz (beklenen=$expected, alinan=$actual)."
                    }
                    Write-Host '  [VISE] Arsiv SHA-256 butunluk dogrulamasi OK.' -ForegroundColor Green
                }
            } catch {
                if ($_.Exception.Message -like 'SHA-256*') { throw }
            }
        }
    } finally {
        $wc.Dispose()
    }

    Write-Host '  [VISE] Arsiv gecici klasore cikariliyor...' -ForegroundColor Cyan
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [System.IO.Compression.ZipFile]::ExtractToDirectory($zipPath, $extractDir)

    $installer = Get-ChildItem -LiteralPath $extractDir -Filter 'Install-VISE.cmd' -Recurse -File | Select-Object -First 1
    if ($null -eq $installer) {
        throw 'VISE arsivi icinde Install-VISE.cmd bulunamadi.'
    }

    Write-Host "  [VISE] Resmi VISE kurucusu baslatiliyor ($tag)..." -ForegroundColor Cyan
    & $installer.FullName /install $targetDir -Menu vise
    $rc = $LASTEXITCODE
    if ($rc -ne 0) {
        Write-Host "  [HATA] Install-VISE.cmd cikis kodu: $rc" -ForegroundColor Red
        exit $rc
    }
    exit 0
} catch {
    Write-Host "  [HATA] VISE kurulum hatasi: $($_.Exception.Message)" -ForegroundColor Red
    exit 3
} finally {
    if ([IO.Directory]::Exists($tmpDir)) {
        Remove-Item -LiteralPath $tmpDir -Recurse -Force -ErrorAction SilentlyContinue
    }
}
