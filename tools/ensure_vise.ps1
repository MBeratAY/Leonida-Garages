param(
    [Parameter(Mandatory = $true)]
    [string]$VodkaDir
)
$ErrorActionPreference = "Stop"

$luauAsi = Join-Path $VodkaDir "plugins\vise-luau.asi"
$viseIni = Join-Path $VodkaDir "vise.ini"

if ((Test-Path -LiteralPath $luauAsi) -and (Test-Path -LiteralPath $viseIni)) {
    Write-Host "[OK] VISE zaten kurulu, mevcut kuruluma dokunulmadi." -ForegroundColor Green
    exit 0
}

Write-Host "[VISE] Mevcut VISE kurulumu bulunamadi. Resmi GitHub reposundan (letilav0/VISE) indiriliyor..." -ForegroundColor Cyan
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
$headers = @{ "User-Agent" = "LeonidaGarages-Installer/1.1.0" }
$release = Invoke-RestMethod -Uri "https://api.github.com/repos/letilav0/VISE/releases/latest" -Headers $headers

$zipAsset = $release.assets | Where-Object {
    $_.name -match '\.zip$' -and $_.name -notmatch '(?i)(sdk|source|src|pdb|symbols)'
} | Select-Object -First 1
if (-not $zipAsset) { $zipAsset = $release.assets | Where-Object { $_.name -match '\.zip$' } | Select-Object -First 1 }
if (-not $zipAsset) { throw "VISE release icinde uygun .zip bulunamadi!" }

$tmpDir  = Join-Path $env:TEMP ("leonida_vise_" + [Guid]::NewGuid().ToString("N"))
$zipPath = Join-Path $tmpDir $zipAsset.name
$extDir  = Join-Path $tmpDir "extracted"

try {
    New-Item -ItemType Directory -Path $extDir -Force | Out-Null
    Write-Host "[VISE] Indiriliyor: $($zipAsset.name) ($($release.tag_name))..." -ForegroundColor Cyan
    Invoke-WebRequest -Uri $zipAsset.browser_download_url -OutFile $zipPath -Headers $headers -UseBasicParsing

    $actualHash = (Get-FileHash -LiteralPath $zipPath -Algorithm SHA256).Hash.ToLowerInvariant()
    $expectedHash = $null
    if ($zipAsset.PSObject.Properties["digest"] -and $zipAsset.digest -match '^sha256:([0-9a-fA-F]{64})$') {
        $expectedHash = $Matches[1].ToLowerInvariant()
    } else {
        $shaAsset = $release.assets | Where-Object { $_.name -match '(?i)(sha256|checksum)' } | Select-Object -First 1
        if ($shaAsset) {
            $shaText = (Invoke-WebRequest -Uri $shaAsset.browser_download_url -Headers $headers -UseBasicParsing).Content
            $lines = $shaText -split "\r?\n"
            foreach ($line in $lines) {
                if ($line -match '([0-9a-fA-F]{64})' -and ($line -like "*$($zipAsset.name)*" -or ($lines | Where-Object { $_.Trim() }).Count -eq 1)) {
                    $expectedHash = $Matches[1].ToLowerInvariant()
                    break
                }
            }
        }
    }

    if ($expectedHash) {
        if ($actualHash -ne $expectedHash) { throw "SHA-256 uyusmazligi! Beklenen: $expectedHash | Indirilen: $actualHash" }
        Write-Host "[OK] SHA-256 dogrulandi: $actualHash" -ForegroundColor Green
    } else {
        Write-Host "[BILGI] Indirilen dosya SHA-256: $actualHash" -ForegroundColor Yellow
    }

    Expand-Archive -LiteralPath $zipPath -DestinationPath $extDir -Force
    $payloadRoot = $extDir
    $foundIni = Get-ChildItem -LiteralPath $extDir -Recurse -File -Filter "vise.ini" | Select-Object -First 1
    if ($foundIni) { $payloadRoot = $foundIni.Directory.FullName }
    else {
        $foundPlugins = Get-ChildItem -LiteralPath $extDir -Recurse -Directory -Filter "plugins" | Select-Object -First 1
        if ($foundPlugins) { $payloadRoot = $foundPlugins.Parent.FullName }
    }

    Copy-Item -Path (Join-Path $payloadRoot "*") -Destination $VodkaDir -Recurse -Force
    if (-not (Test-Path -LiteralPath $luauAsi)) { throw "VISE cikartildi ancak plugins\vise-luau.asi dogrulanamadi!" }
    Write-Host "[OK] VISE $($release.tag_name) basariyla kuruldu." -ForegroundColor Green
} finally {
    if (Test-Path -LiteralPath $tmpDir) { Remove-Item -LiteralPath $tmpDir -Recurse -Force -ErrorAction SilentlyContinue }
}
