# Leonida Garages v1.0.2 (Ocean Beach Garage) — Kurulum ve Kullanım Rehberi

GTA VI (VODKA / VISE) için **Ocean Beach Mall 1. kat** konumunda çalışan, **5 araç kapasiteli**, oyunun yerel kayıt (save) ve mülk sistemine tam entegre fiziksel garaj modu.

---

## Özellikler

- **5 Fiziksel Park Slotu:** Ocean Beach Mall 1. kattaki otopark alanında 5 ayrı araç kalıcı olarak park edilebilir; oyun kaydedilip yeniden yüklendiğinde araçlar korunur.
- **Telefon Emlak (Real Estate) Uygulaması:** Garaj, oyunun orijinal Emlak uygulamasında listelenir, satın alınabilir ve **"Haritada Gör"** tuşu doğrudan garaja odaklanır.
- **Yerel Harita Bilgi Kartları, İkonlar ve Lejand:**
  - **Satılık durumdayken:** Siyah garaj + `$` simgesi, fiyat, açıklama, park yeri sayısı (`5`) ve `Uygulamada Gör` bilgisi görünür.
  - **Satın alındıktan sonra (0–4 araç parklıyken):** Sade turkuaz garaj simgesi, parklı araç isimleri ve `+N BOŞ PARK YERİ` bilgisi görünür.
  - **Tam doluyken (5/5 araç parklı):** Orijinal garajlarla birebir uyumlu şekilde `Otopark Dolu` bilgisi ve turkuaz garaj simgesinin sağ üstünde **beyaz araç rozeti** görünür.
  - **ARAÇLAR → GARAJLAR** sol lejand listesine otomatik olarak eklenir; `Store n' Bolt` dahil diğer tüm satılık garajların harita/liste görünürlüğü korunur.
- **Takılmasız NPC Araç Koruması:** Garajdaki 5 park slotunda rastgele NPC araçlarının doğması engellenir; kendi getirdiğiniz araçlara dokunulmaz.
- **Ana Oyun Dosyalarına Dokunmaz:** `levels.rpf` değiştirilmez; yalnızca 6 hafif `loose` override dosyası + 1 VISE eklentisi + 1 Luau betiği kullanır.

---

## Gereksinimler ve Paket İçeriği

| Bileşen | Durum | Açıklama |
| :--- | :--- | :--- |
| **GTA VI (Build `1.0.2.1`)** | Kullanıcıda olmalı | `game_scarlett_master.exe` Build `1.0.2.1` sürümü |
| **Runner (`VODKA` vb.)** | Kullanıcıda olmalı | GTA VI'yı PC'de çalıştıran runner (`VODKA`, `Victory`, `LARP`, `Darner` vb.) |
| **VISE Mod Altyapısı** | **Otomatik İndirilir!** | Kurulu değilse `KURULUM.cmd` en güncel resmi [VISE](https://github.com/letilav0/VISE/releases/latest) sürümünü GitHub'dan SHA-256 doğrulamasıyla otomatik indirip kurar. Zaten kuruluysa mevcut VISE sürümünüze dokunmaz. |
| **VC++ Redistributable** | **Gerekmez** | `Garaj28Unlock.asi` statik CRT (`/MT`) ile derlenmiştir; yalnızca `KERNEL32.dll` kullanır. |

### Paket Klasör Yapısı (Hafif ve Temiz — ~18.5 MB)

- `KURULUM.cmd` — Akıllı otomatik kurulum aracı (VISE kuruluysa dokunmaz, eksikse en güncel resmi VISE sürümünü GitHub'dan otomatik indirip kurar, ardından garaj modunu yükler).
- `KALDIR.cmd` — Yalnızca **Leonida Garages** dosyalarını temizce kaldırır (VISE altyapısına ve diğer modlarınıza dokunmaz).
- `SETUP_GUIDE.md` — Bu rehber.
- `mod_files\` — Leonida Garages mod dosyaları (8 dosya).

---

## Kurulum

> **Önemli:** Kuruluma başlamadan önce oyunu kapatın ve `.zip` arşivini **tamamen bir klasöre çıkarın**. `.zip` dosyasının içinden doğrudan `.cmd` çalıştırmayın.

### Yöntem 1: Otomatik Kurulum (Önerilen)

1. `leonida_garages_v1.0.2.zip` dosyasını bir klasöre çıkarın.
2. Çıkardığınız klasörde **`KURULUM.cmd`** dosyasına çift tıklayın.
3. Betik `%LOCALAPPDATA%\VODKA` klasörünü otomatik algılar:
   - Klasör doğruysa doğrudan **ENTER** tuşuna basın.
   - VODKA veya başka bir runner (Victory, LARP, Darner vb.) farklı bir konumdaysa tam klasör yolunu yapıştırıp **ENTER** tuşuna basın.
4. **Akıllı VISE Kontrolü:**
   - Hedef klasörde VISE zaten kuruluysa mevcut kurulumunuza **dokunulmaz** (internete bile bağlanmaz) ve doğrudan garaj modu kurulur.
   - Hedef klasörde VISE eksikse betik bunu tespit eder ve onayınızla en güncel resmi **VISE** sürümünü `github.com/letilav0/VISE/releases/latest` üzerinden indirip SHA-256 doğrulayarak otomatik kurar, ardından geçici dosyaları temizler.
5. Betik ayrıca başka `loose` modlarla olası dosya çakışmalarını kontrol eder ve `[BASARILI]` mesajıyla kurulumu doğrular.

### Yöntem 2: Manuel Kurulum

1. **VISE Altyapısı (henüz kurulu değilse):**
   - [Resmi VISE Releases](https://github.com/letilav0/VISE/releases/latest) sayfasından en güncel `VISE-Runner-Bundle-*-windows-x64.zip` paketini indirip çıkarın ve `Install-VISE.cmd` ile runner klasörünüze (`%LOCALAPPDATA%\VODKA` vb.) kurun.
   - VISE zaten kuruluysa bu adımı atlayın.
2. **Mod Dosyaları:**
   - `%LOCALAPPDATA%\VODKA` (veya kullandığınız runner) klasörünü açın (`Win + R` → `%LOCALAPPDATA%\VODKA` → Enter).
   - Bu paketteki **`mod_files`** klasörünün içindeki 3 klasörü (`plugins`, `scripts`, `mods`) doğrudan hedef klasörün içine kopyalayıp birleştirin.
3. Kurulum sonrası şu 8 mod dosyasının yerinde olduğunu doğrulayın:
   - `plugins\Garaj28Unlock.asi`
   - `scripts\ocean_beach_garage.luau`
   - `mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_awards_sp.rpf`
   - `mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_price_sp.rpf`
   - `mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_sp.rpf`
   - `mods\loose\oceanbeach-garaj\story000\data\itemdatabase\catalog_unlocks_sp.zmt`
   - `mods\loose\oceanbeach-garaj\story000\levels\americas\script_data.rpf`
   - `mods\loose\oceanbeach-garaj\story000\levels\americas\systems_gamemode_data\systems_gamemode_story000_data.rpf`

*(Herhangi bir `.ini` ayarı düzenlemenize gerek yoktur; `vise-vfs.asi` ve `vise-luau.asi` dosyaları otomatik yükler.)*

---

## Oyun İçi Kullanım ve Önemli Notlar

1. **Garajı Satın Alma:** Hikâye modunda garajlar açıldığında (Atlantic Court Garajı ile eşzamanlı), telefonunuzdaki **Emlak (Real Estate)** uygulamasından **Ocean Beach Garage** mülkünü seçip satın alabilirsiniz.
2. **Araç Park Etme:** Garajı satın aldıktan sonra Ocean Beach Mall 1. kattaki otopark alanına aracınızla girip 5 park slotundan birine bırakıp araçtan indiğinizde oyun aracınızı otomatik olarak kaydeder. Araca tekrar binip garajdan çıkardığınızda slottan otomatik düşer.
3. **Diğer Modlarla Uyumluluk:** Başka bir `loose` mod yukarıdaki 6 `story000` dosyasından birini değiştiriyorsa `vise-vfs` aynı dosya için yalnızca tek bir override yükler. Böyle bir çakışma varsa `KURULUM.cmd` sizi önceden uyarır.

---

## Kaldırma

- **Otomatik (yalnızca garaj modu):** **`KALDIR.cmd`** dosyasına çift tıklayıp onaylayın.
- **Manuel (yalnızca garaj modu):** Hedef runner klasöründen (`%LOCALAPPDATA%\VODKA` vb.) şu 3 öğeyi silin:
  1. `plugins\Garaj28Unlock.asi`
  2. `scripts\ocean_beach_garage.luau`
  3. `mods\loose\oceanbeach-garaj\` klasörü
- **VISE Altyapısını Kaldırma (isteğe bağlı):** `KALDIR.cmd` diğer modlarınızın bozulmaması için VISE'ı silmez. VISE'ı da kaldırmak isterseniz resmi VISE kurucusundaki (`Install-VISE.cmd`) **`[2] Uninstall VISE`** seçeneğini kullanabilirsiniz.

Ana oyun dosyalarınıza, kayıtlarınıza ve diğer modlarınıza dokunulmaz.

---

## Sorun Giderme

Mod oyun içinde görünmezse `%LOCALAPPDATA%\VODKA\vise.log` dosyasını açıp şu satırların bulunduğunu kontrol edin:

- `[vise-vfs] initial scan: 6 loose override(s)` (veya başka loose modlarınız varsa daha fazla)
- `[GARAJ28] v1.0.2 aktif (5-slot) | area=1/1/1 ev=1/1 | card=1/1/1/1 lot=1 | legend=1/1/1/1/1 | guard=1/1/1 sdisc=1`
- `[GARAJ28] INIT v1.0.2 | ISIM=true`

Eğer `hook ... basarisiz` uyarısı görüyorsanız oyun sürümünüz Build `1.0.2.1` ile uyuşmuyor olabilir (eklenti güvenlik amacıyla uyumsuz sürümde kendini devre dışı bırakır).

---

## Quick Install (English)

1. Extract `leonida_garages_v1.0.2.zip` completely to a folder.
2. Close GTA VI / VODKA (or your runner).
3. Run **`KURULUM.cmd`** and press **ENTER** to install into `%LOCALAPPDATA%\VODKA` (or paste your runner directory).
   - If **VISE** is already installed, your existing VISE setup is left untouched (no network call).
   - If **VISE** is missing, the installer automatically fetches the latest official **VISE** release from `https://github.com/letilav0/VISE/releases/latest`, verifies its SHA-256 checksum, installs it, and cleans up temporary files.
4. Requires GTA VI Build **1.0.2.1** and a PC runner (e.g., VODKA, Victory, LARP, Darner). No extra VC++ Redistributable required.
5. To remove only Leonida Garages (keeping VISE and other mods intact), run **`KALDIR.cmd`**.
