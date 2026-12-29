# Leonida Garages v1.0.2 — Wave 1: Ocean Beach Garage

The first stable release of **Leonida Garages** — adding a fully native, 5-vehicle physical garage at **Ocean Beach Mall (1st Floor)** with zero edits to `levels.rpf`.

---

## Highlights

- **5 Native Physical Parking Slots:** Drive in, park up to 5 vehicles, save & reload — every vehicle persists through the game's own real-estate storage system.
- **Real Estate Phone App Integration:** Purchasable directly inside the phone Real Estate app (unlocks alongside Atlantic Court Garage) with working **View on Map** focus.
- **Native Pause Map Cards, Legend & Icons:**
  - **For Sale:** Black garage `$` icon, price, description, spot count (`5`), and *View in App*.
  - **Owned (0–4 vehicles):** Clean teal garage icon with live stored-vehicle list and `+N FREE SPOTS`.
  - **Full (5/5 vehicles):** Vanilla `Parking Full` card + top-right white car badge on both map and `VEHICLES → GARAGES` legend.
  - **Vanilla Property Preservation:** Automatically keeps unlocked vanilla properties (including `Store n' Bolt`) synchronized on the map and legend.
- **Zero-Hitch NPC Slot Protection:** Prevents random ambient NPC vehicles from spawning in the 5 garage slots without affecting player or parked vehicles.
- **Lightweight Package & Smart Auto-VISE Installer (~18.5 MB):** No stale third-party binary bloat! `KURULUM.cmd` checks whether VISE is installed — leaving existing VISE setups untouched, or automatically downloading & installing the **latest official VISE release** directly from [github.com/letilav0/VISE](https://github.com/letilav0/VISE/releases/latest) (with SHA-256 verification and automatic temp cleanup).

---

## Quick Install

1. Download **`leonida_garages_v1.0.2.zip`** below and **extract it completely** to a folder.
2. Close the game / runner.
3. Double-click **`KURULUM.cmd`** and press **ENTER** (targets `%LOCALAPPDATA%\VODKA` by default, or paste your custom runner path).
4. Launch the game and buy **Ocean Beach Garage** from the phone Real Estate app.

To uninstall only the garage mod (preserving VISE and other mods), run **`KALDIR.cmd`**.

---

## Requirements & Verification

- **Game Build:** `1.0.2.1` (`game_scarlett_master.exe`)
- **Runner:** VODKA, Victory, LARP, Darner, or any VISE-compatible runner
- **Extra Dependencies:** None (`KURULUM.cmd` installs the latest official VISE automatically if missing; `Garaj28Unlock.asi` uses static `/MT` CRT, `KERNEL32.dll` only)
- **Expected `vise.log` lines:**
  - `[GARAJ28] v1.0.2 aktif (5-slot) | area=1/1/1 ev=1/1 | card=1/1/1/1 lot=1 | legend=1/1/1/1/1 | guard=1/1/1 sdisc=1`
  - `[GARAJ28] INIT v1.0.2 | ISIM=true`

---

## What's Next?

**Leonida Garages** is an expandable project — new multi-slot physical garages in other Leonida districts are coming next. Leave a comment in **Issues / Discussions** to vote on the next location!
