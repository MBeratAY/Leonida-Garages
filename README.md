<div align="center">

# Leonida Garages

### Native Multi-Slot Physical Garage Expansion — Built on VISE

[![Release](https://img.shields.io/badge/Release-v1.0.2-00d4aa?style=for-the-badge)](../../releases/latest)
[![Target Build](https://img.shields.io/badge/Build-1.0.2.1-1f2937?style=for-the-badge)](#requirements)
[![VISE Auto-Install](https://img.shields.io/badge/VISE-Auto--Installer-2563eb?style=for-the-badge)](#installation)
[![Zero levels.rpf Edits](https://img.shields.io/badge/levels.rpf-Untouched-16a34a?style=for-the-badge)](#architecture)
[![License: MIT](https://img.shields.io/badge/License-MIT-f59e0b?style=for-the-badge)](LICENSE)

**Not a menu spawner — real, buyable, save-persistent physical garages integrated directly into the phone Real Estate app, native Pause Map info cards, map legend, and vehicle storage system.**

[English](#-overview) • [Türkçe](#-türkçe-özet) • [Download Latest Release](../../releases/latest) • [Setup Guide](SETUP_GUIDE.md) • [Roadmap](#-roadmap)

</div>

---

<!-- Add your showcase screenshots here once uploaded to GitHub Issues / assets/ -->
<!--
| For Sale & Real Estate App | 5 Physical Slots (Ocean Beach Mall) | Pause Map Info Card & Legend | Full Garage Badge (5/5) |
| :---: | :---: | :---: | :---: |
| ![For Sale](assets/01_forsale.jpg) | ![5 Slots](assets/02_parked.jpg) | ![Legend](assets/03_legend.jpg) | ![Full](assets/04_full.jpg) |
-->

## ✨ Overview

**Leonida Garages** expands story mode with brand-new, fully native multi-vehicle physical garages across Leonida — without touching `levels.rpf` or breaking existing properties.

### Wave 1 — Included Now (`v1.0.2`)

| # | Garage | District | Capacity | Status |
| :---: | :--- | :--- | :---: | :---: |
| **1** | **Ocean Beach Garage** *(Ocean Beach Mall — 1st Floor)* | Ocean Beach | **5 Vehicles** | ✅ Live (`v1.0.2`) |
| **2** | *Community Vote — Next District* | *TBD* | *5–10 Vehicles* | 🗳️ Planned (`v1.1`) |

### What Makes It Native?

- **In-Game Phone Real Estate App:** Appears alongside vanilla properties, purchasable with in-game cash, with a working **"View on Map"** focus button.
- **True Native Save Persistence (5 Physical Slots):** Drive in, park in any of the 5 spots, step out — the engine saves your vehicles directly in your standard story save. Drive them back out to free the slot.
- **Native Pause Map Info Cards & Icons:**
  - **For Sale:** Black garage + `$` icon, price, description, spot count (`5`), and *View in App* prompt.
  - **Owned (0–4 vehicles parked):** Clean teal garage icon showing stored vehicle names and `+N FREE SPOTS`.
  - **Parking Full (5/5 vehicles parked):** Automatically switches to the vanilla **`Parking Full`** card and displays the top-right **white vehicle badge** on both the map icon and the legend list.
- **Pause Map Legend (`VEHICLES → GARAGES`):** Automatically registers in the native Garages category while preserving every vanilla property (including `Store n' Bolt`).
- **Zero-Hitch NPC Vehicle Protection:** Blocks random ambient car generators across all 5 parking slots without touching player vehicles or parked garage cars.
- **Safe & Reversible:** Never modifies `levels.rpf`. Built with static CRT (`/MT`, `KERNEL32.dll` only — no VC++ Redistributable required).

---

## 📦 Requirements

- **Game Build:** `1.0.2.1` (`game_scarlett_master.exe`)
- **PC Runner:** VODKA, Victory, LARP, Darner, or any VISE-compatible runner
- **VISE Mod Framework:** **Automatically checked & installed** by `KURULUM.cmd` from the latest official [VISE GitHub Release](https://github.com/letilav0/VISE/releases/latest) (with SHA-256 verification) if not already present — **no manual downloads needed!**
- **Extra Runtime Libraries:** None required

---

## 🚀 Installation

1. Download **`leonida_garages_v1.0.2.zip`** from [**Releases**](../../releases/latest) and **extract the entire archive** to a folder. *(Do not run scripts directly from inside the ZIP.)*
2. Close the game / runner.
3. Double-click **`KURULUM.cmd`** and press **ENTER** to confirm `%LOCALAPPDATA%\VODKA` (or paste your custom runner folder path):
   - If **VISE** is **already installed**, your existing VISE files and `vise.ini` are left completely untouched (zero network calls).
   - If **VISE** is **missing**, the installer detects it automatically and offers to download & install the **latest official VISE release** directly from [github.com/letilav0/VISE](https://github.com/letilav0/VISE/releases/latest) (SHA-256 verified, temporary files cleaned automatically).
   - Automatically checks for potential conflicts with other `loose` mods.
4. Launch the game through your runner and purchase **Ocean Beach Garage** from the phone's **Real Estate** app (unlocks alongside Atlantic Court Garage).

To remove only this mod while keeping VISE and your other mods intact, run **`KALDIR.cmd`**.  
For manual installation & troubleshooting steps, see [**SETUP_GUIDE.md**](SETUP_GUIDE.md).

---

## 🧩 Architecture

```text
Leonida-Garages/
├── src/
│   ├── plugin.cpp               # Native C++20 VISE plugin (ABI 1.1, static /MT CRT)
│   └── CMakeLists.txt           # CMake build script (requires VISE Developer SDK)
├── scripts/
│   └── ocean_beach_garage.luau  # Map blip state, full-garage badge, NPC slot guard, discovery sync
├── installer/
│   ├── KURULUM.cmd              # Smart installer (auto-detects VISE & loose-mod conflicts)
│   └── KALDIR.cmd               # Clean uninstaller (preserves VISE & other mods)
└── SETUP_GUIDE.md               # Detailed Turkish + English installation & troubleshooting guide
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
- [ ] **v1.1:** Second physical multi-slot garage (location chosen by community vote in Discussions!)
- [ ] **v1.2:** Multi-garage config & zero-archive diff patching (eliminating loose `.rpf` redistribution completely)
- [ ] **v2.0:** Leonida Real Estate Expansion Pack (multiple districts, 5–10 car physical lots)

> **Want to pick the next garage location?** Open a suggestion or vote in [**Issues / Discussions**](../../issues)!

---

## 🇹🇷 Türkçe Özet

**Leonida Garages**, hikâye moduna `levels.rpf` dosyasına hiç dokunmadan yeni, **tam yerel (native) çok araçlı fiziksel garajlar** ekleyen genişletilebilir bir VISE mod projesidir.

- **İlk Garaj (`v1.0.2`) — Ocean Beach Garage:** Ocean Beach Mall 1. katta **5 araçlık** fiziksel otopark.
- **Tam Oyun İçi Entegrasyon:** Telefonun orijinal **Emlak (Real Estate)** uygulamasından satın alınır; park edilen 5 araç oyunun kendi save sistemine kalıcı olarak kaydedilir.
- **Orijinal Harita Kartları & İkonlar:** Satılık siyah `$` ikonu, 0–4 araçta sade turkuaz garaj ikonu, **5/5 tam doluyken `Otopark Dolu` kartı + sağ üst beyaz araç rozeti** ve sol `ARAÇLAR → GARAJLAR` lejand kaydı.
- **Hafif Paket / Otomatik Güncel VISE Kurulumu:** `KURULUM.cmd` hedef klasörde VISE kuruluysa dokunmaz; eksikse en güncel resmi [VISE](https://github.com/letilav0/VISE/releases/latest) sürümünü GitHub'dan SHA-256 doğrulayarak otomatik indirip kurar.
- **Ayrıntılı Türkçe kurulum ve sorun giderme rehberi:** [SETUP_GUIDE.md](SETUP_GUIDE.md)

---

## 🙏 Credits & Disclaimer

- **VISE Framework:** Built on [VISE](https://letilav0.github.io/VISE/) by **letilav0** (MIT License).
- **Disclaimer:** Unofficial, non-commercial community modification. Not affiliated with or endorsed by Rockstar Games or Take-Two Interactive.
