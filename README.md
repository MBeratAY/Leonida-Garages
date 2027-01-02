<div align="center">

# Leonida Garages

**Native Multi-Slot Physical Garage Expansion — Built on VISE**

![Release](https://img.shields.io/badge/RELEASE-V1.1.0-00d1b2?style=for-the-badge)
![Build](https://img.shields.io/badge/BUILD-1.0.2.1-2b3137?style=for-the-badge)
![VISE](https://img.shields.io/badge/VISE-AUTO--INSTALLER-2563eb?style=for-the-badge)
![levels.rpf](https://img.shields.io/badge/LEVELS.RPF-UNTOUCHED-16a34a?style=for-the-badge)
![License](https://img.shields.io/badge/LICENSE-MIT-f59e0b?style=for-the-badge)

*Not a menu spawner — real, buyable, save-persistent physical garages integrated directly into the phone Real Estate app, custom listing photos, native Pause Map info cards, map legend, and vehicle storage system.*

[English](#-overview) · [Türkçe](#-türkçe-özet) · [Download Latest Release](https://github.com/CRPlanner/Leonida-Garages/releases/latest) · [Setup Guide](SETUP_GUIDE.md) · [Roadmap](#-roadmap)

</div>

---

## ✨ Overview

**Leonida Garages** expands story mode with brand-new, fully native multi-vehicle physical garages across Leonida — without touching `levels.rpf` or breaking existing properties.

### Wave 1 — Included Now (`v1.1.0`)

| # | Garage | District | Capacity | Status |
| :---: | :--- | :--- | :---: | :---: |
| **1** | **Ocean Beach Garage** *(Ocean Beach Mall — 1st Floor)* | Ocean Beach | **10 Vehicles** | ✅ Live (`v1.1.0`) |
| **2** | *Community Vote — Next District* | TBD | *5–10 Vehicles* | 🗳️ Planned (`v1.2`) |

### What Makes It Native?

- **In-Game Phone Real Estate App & 4 Custom Listing Photos:** Appears alongside vanilla properties, purchasable with in-game cash, complete with a **4-photo carousel (`1/4` – `4/4`, `512x512` BC7)** and a working **"View on Map"** focus button.
- **True Native Save Persistence (10 Physical Slots):** Drive in, park in any of the **10** spots, step out — the engine saves your vehicles directly in your standard story save. Drive them back out to free the slot.
- **Native Pause Map Info Cards & Icons:**
  - **For Sale:** Black garage `$` icon, price, description, spot count (`10`), and *View in App* prompt.
  - **Owned (0–9 vehicles parked):** Clean teal garage icon showing stored vehicle names and `+N FREE SPOTS`.
  - **Parking Full (10/10 vehicles parked):** Automatically switches to the vanilla `Parking Full` card and displays the top-right **white vehicle badge** on both the map icon and the legend list.
- **Pause Map Legend (`VEHICLES -> GARAGES`):** Automatically registers in the native Garages category while preserving every vanilla property (including `Store n' Bolt`).
- **Zero-Hitch NPC Vehicle Protection:** Blocks ambient and scenario NPC vehicles across all **10** parking slots without touching player vehicles or parked garage cars.
- **Clean Patcher & Zero Game Files:** The repository and Clean edition ship **zero copyrighted `.rpf`, `.ttpf`, or `.zmt` archives**. Everything is patched locally onto your own game data into the runner's `loose` folder.
- **Safe & Reversible:** Never modifies `levels.rpf` or original game archives. Built with static CRT (`/MT`, `KERNEL32.dll` only — no VC++ Redistributable required).

---

## 📦 Requirements

- **Game Build:** `1.0.2.1` (`game_scarlett_master.exe`)
- **PC Runner:** VODKA, Victory, LARP, Darner, or any VISE-compatible runner
- **VISE Mod Framework:** Automatically checked & installed by `KURULUM.cmd` from the latest official [VISE GitHub Release](https://github.com/letilav0/VISE/releases/latest) (with SHA-256 verification) if not already present — **no manual downloads needed!**
- **vicerpf-modloader:** `vicerpf_mods.dll` inside `<runner>\mods\` (required to load loose overrides)
- **Clean Patcher Edition Only:** **Node.js (v18+)** and **vicerpf v0.16+** (used only during `KURULUM.cmd` local build; ~15–30 seconds)

---

## 🚀 Installation

1. Download **`leonida-garages-v1.1.0-clean.zip`** (~2 MB, recommended) *(or `leonida-garages-v1.1.0-full-rpf.zip` if available)* from [Releases](https://github.com/CRPlanner/Leonida-Garages/releases/latest) and **extract the entire archive** to a folder. *(Do not run scripts directly from inside the ZIP.)*
2. Close the game / runner.
3. Double-click **`KURULUM.cmd`** (targets `%LOCALAPPDATA%\VODKA` by default):
   - If **VISE is already installed**, your existing VISE files and `vise.ini` are left completely untouched.
   - If **VISE is missing**, `tools\ensure_vise.ps1` automatically downloads & installs the latest official release from [github.com/letilav0/VISE](https://github.com/letilav0/VISE) (SHA-256 verified, temporary files cleaned automatically).
   - For the **Clean** edition, confirm your GTA VI `Game` folder and `vicerpf.exe` path when prompted — local loose files and the 4 phone listing photos will be packed in ~15–30 seconds.
4. Launch the game through your runner and purchase **Ocean Beach Garage** from the phone's **Real Estate** app (unlocks alongside Atlantic Court Garage).

To remove only this mod while keeping VISE and your other mods intact, close the game and run **`KALDIR.cmd`**.

For manual installation & troubleshooting steps, see [SETUP_GUIDE.md](SETUP_GUIDE.md).

---

## 🧩 Architecture

```text
Leonida-Garages/
├── src/
│   ├── plugin.cpp                   # Native C++20 VISE plugin (static /MT CRT)
│   └── CMakeLists.txt               # CMake build script (requires VISE Developer SDK)
├── plugins/
│   └── Garaj28Unlock.asi            # Prebuilt C++ plugin
├── scripts/
│   └── leonida_garages.luau         # Multi-garage blip state, full badge, NPC slot guard, discovery sync
├── config/
│   └── garages.json                 # Multi-garage coordinates, slots, pricing & metadata config
├── assets/
│   └── ocean_beach_garage/
│       └── obg_photo_01..04.png     # 4 custom 512x512 Real Estate phone listing photos
├── tools/
│   ├── build_leonida_garages.js     # Local catalog / realestate XML builder
│   ├── pack_photos.js               # PSIN Block-2 + ttdb_ui.ttpf 4-photo injector
│   ├── install_clean.js             # Clean local patcher orchestrator
│   └── ensure_vise.ps1              # Smart Auto-VISE verifier & downloader (SHA-256)
├── KURULUM.cmd                      # 1-click installer
├── KALDIR.cmd                       # Clean uninstaller (preserves VISE & other mods)
└── SETUP_GUIDE.md                   # Turkish + English installation & troubleshooting guide
```

### Building the C++ Plugin from Source

Requires Visual Studio 2022+ (MSVC x64), CMake 3.24+, and the **VISE Developer SDK**:

```powershell
cmake -S src -B build -DCMAKE_PREFIX_PATH="path\to\VISE-Developer-SDK"
cmake --build build --config Release
```

Output: `build\modules\Release\Garaj28Unlock.asi` (depends only on `KERNEL32.dll`).

---

## 🗺️ Roadmap

- [x] **v1.0.2 (Wave 1):** Ocean Beach Garage (5 native physical slots, full UI/map/legend/save integration, smart 1-click installer with automatic latest-VISE setup)
- [x] **v1.1.0 (Wave 1 Major Update):** Upgraded Ocean Beach Garage to **10 physical slots**, added **4 custom Real Estate app photos**, multi-garage config (`garages.json`), and **Clean Local Patcher** (eliminating `.rpf`/`.ttpf` redistribution completely)
- [ ] **v1.2 (Wave 2):** Second physical multi-slot garage (location chosen by community vote in Discussions!)
- [ ] **v2.0:** Leonida Real Estate Expansion Pack (multiple districts, 5–10 car physical lots)

> Want to pick the next garage location? Open a suggestion or vote in [Issues / Discussions](https://github.com/CRPlanner/Leonida-Garages/issues)!

---

## 🇹🇷 Türkçe Özet

**Leonida Garages**, hikâye moduna `levels.rpf` dosyasına hiç dokunmadan yeni, **tam yerel (native) çok araçlı fiziksel garajlar** ekleyebilen genişletilebilir bir VISE mod projesidir.

- **İlk Garaj (`v1.1.0`) — Ocean Beach Garage:** Ocean Beach Mall 1. katta **10 araçlık** fiziksel otopark.
- **4 Özel İlan Fotoğraflı Emlak Uygulaması:** Telefonun orijinal **Emlak (Real Estate)** uygulamasında 4 fotoğraflı galeri (`1/4` – `4/4`) ile listelenir; park edilen 10 araç oyunun kendi save sistemine kalıcı olarak kaydedilir.
- **Orijinal Harita Kartları & İkonlar:** Satılık siyah `$` ikonu, 0–9 araçta sade turkuaz garaj ikonu, **10/10 tam doluyken** `Otopark Dolu` kartı + sağ üst beyaz araç rozeti ve sol `ARAÇLAR -> GARAJLAR` lejand kaydı.
- **Temiz Yama (~2 MB) + Otomatik Güncel VISE Kurulumu:** `KURULUM.cmd` telifli oyun dosyası barındırmadan kendi oyununuz üzerinden ~15–30 saniyede yerel yama üretir; hedef klasörde VISE kuruluysa dokunmaz, eksikse en güncel resmi VISE sürümünü GitHub'dan SHA-256 doğrulayarak otomatik kurar.
- Ayrıntılı kurulum ve sorun giderme rehberi: [SETUP_GUIDE.md](SETUP_GUIDE.md)

---

## 🙏 Credits & Disclaimer

- **VISE Framework:** Built on [VISE](https://github.com/letilav0/VISE) by **letilav0** (MIT License).
- **vicerpf & vicerpf-modloader:** Local archive/texture patching and loose override loading powered by [vicerpf](https://github.com/0x000NULL/vicerpf) and [vicerpf-modloader](https://github.com/0x000NULL/vicerpf-modloader) by **0x000NULL**.
- **Disclaimer:** Unofficial, non-commercial community modification. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
