# Open-HS-02A-PRO

Open-source bare-metal C firmware for the **FNIRSI HS-02A** smart USB-PD soldering iron (`Nationstech N32G43x`, ARM Cortex-M4F, 128 KB Flash) — built from full Ghidra reverse engineering and live hardware verification.

| Boot Splash (`Open-HS-02A-PRO`) | Standby (`→ [OK] ←`) | Heating (`248 °C`) |
| :---: | :---: | :---: |
| ![Boot Splash](docs/screenshots/01_boot_splash.png) | ![Standby](docs/screenshots/02_standby_ok.png) | ![Heating](docs/screenshots/03_heating_active.png) |

| Ready (`330 °C`) | Live Temp/Power Graph | Nordic Ice Theme |
| :---: | :---: | :---: |
| ![Ready](docs/screenshots/04_ready_stable.png) | ![Live Graph](docs/screenshots/07_live_graph.png) | ![Nordic Ice](docs/screenshots/08_nordic_ice_theme.png) |

| Settings Menu | Fault (`Low voltage`) |
| :---: | :---: |
| ![Settings](docs/screenshots/05_settings_menu.png) | ![Fault](docs/screenshots/06_fault_low_voltage.png) |

---

## Features (`v1.1.0`)

- **Smooth Boot Splash & Flicker-Free UI:**
  - `Open-HS-02A / PRO EDITION` boot splash with smooth `TIM1_CH3` backlight fade-in (zero white flash or uninitialized GRAM snow).
  - Animated `→ [OK] ←` standby screen with blue `OK` button LED (`PA13`/`PA14`).
  - FNIRSI-style split-panel main screen (7-segment live temperature, `°C`/`°F`, real-time **Watt** readout `W`, cyan power bar, `Set TEMP`, preset boxes `[1][2][3]`, live `DC:` voltage) with dirty-checked rendering for zero flicker.
  - **Live Temperature & Power Graph View:** Hold `(-)` while heating/sleeping to toggle a real-time 78-sample curve of tip temperature and heater duty.
  - **3 Color Themes:** *Classic*, *Nordic Ice*, and *Cyber Amber* selectable in Settings.
- **PID Heater Control, Boost & Safety:**
  - Tuned **PID controller** (derivative-on-measurement + anti-windup) with VBUS-dependent power capping.
  - **Boost Mode:** Hold `(+)` while heating for a 30-second `+20..+50 °C` boost (`BST 30s`).
  - **IMU Freefall Protection:** Cuts heater immediately (`FREEFALL`) if `< 0.30 g` is detected for 150 ms.
  - Heater (`PA8`) is hard-switched OFF with a `2 ms` settling delay before every `ADC_CH2` thermocouple read.
  - **Hardware protections:** `NO TIP` (`ADC >= 4000`), `Low voltage` (`VBUS < 6.0 V`), `OVERTEMP` (`> 465 °C`), `450 °C` cap, and `IWDG` watchdog.
- **Tip Profiles & Persistent Flash Storage (`0x0801F000`):**
  - 18-item Settings Menu including **4 Tip Profiles (`K`, `I`, `BC2`, `B2`)** with per-tip calibration offsets (`-50..+50 °C`).
  - Changes are automatically saved to the dedicated Flash page **`0x0801F000`** (`CFG_VERSION = 2`, Magic `0x48533032` + checksum) when exiting the menu.
  - **Factory calibration** on **`0x0801F800`** is **never modified** and is read-only for the 3-point thermocouple calibration curve.
- **Multi-Tone Buzzer & Verified Peripherals:**
  - **Hardware-PWM Buzzer** (`TIM2_CH1` on `PA15`, AF5) with multi-tone chimes for Boot, Ready, Boost, Warning, and Save.
  - **ST7735S** `160×80` IPS via bitbang SPI (`PA3..PA7`, `PD15` power, `PD14` `TIM1_CH3` backlight PWM)
  - **Dual-IMU** (`MSA311 @ 0x62` / `KXTJ3 @ 0x0E`) via bitbang I²C (`PA9`/`PA10`) for auto-sleep, wake & freefall
  - **USB-PD (`CH224K`)** `9V / 12V / 15V / 20V` via `PB6`/`PB7`

---

## Button Controls

| Action | Function |
| :--- | :--- |
| **`OK` (short press)** | Toggle Standby ↔ Heating / Dismiss fault screen |
| **`OK` (long press, ~0.7 s)** | Open / close Settings Menu (auto-saves modified settings to Flash) |
| **`(-)` / `(+)` (short press)** | Decrease / increase target temperature by `Temp Step` *(auto-swaps in Left-Hand Mode)* |
| **Hold `(+)` (~0.5 s) while Heating** | Toggle **30 s Boost Mode** (`+Boost °C`) |
| **Hold `(-)` (~0.5 s) while Heating/Sleep** | Toggle **Live Temp/Power Graph View** |
| **`(-)` + `(+)` together** *(or hold `(+)` in Standby)* | Cycle through the 3 presets **`[1] → [2] → [3]`** |

---

## User Manuals (PDF)

| English (`Open-HS-02A-PRO_User_Manual.pdf`) | Deutsch (`Open-HS-02A-PRO_Bedienungsanleitung.pdf`) |
| :---: | :---: |
| <a href="docs/Open-HS-02A-PRO_User_Manual.pdf"><img src="docs/images/manual_preview_en.png" width="200" alt="Open-HS-02A-PRO User Manual (English PDF)"></a> | <a href="docs/Open-HS-02A-PRO_Bedienungsanleitung.pdf"><img src="docs/images/manual_preview_de.png" width="200" alt="Open-HS-02A-PRO Bedienungsanleitung (German PDF)"></a> |
| [Download / View English PDF](docs/Open-HS-02A-PRO_User_Manual.pdf) | [Download / View German PDF](docs/Open-HS-02A-PRO_Bedienungsanleitung.pdf) |

---

## Memory Layout & Hardware Reference

| Region | Address Range | Size | Purpose |
| :--- | :--- | :--- | :--- |
| **Bootloader** | `0x08000000 .. 0x080057FF` | 22 KB | Stock FNIRSI USB-MSC Bootloader (untouched) |
| **Custom Firmware** | `0x08005800 .. 0x0801EFFF` | 102 KB | `Open-HS-02A-PRO` (`SCB->VTOR = 0x08005800`, `_estack = 0x20002000`) |
| **Custom Settings** | `0x0801F000 .. 0x0801F7FF` | 2 KB | Persistent user settings |
| **Factory Calibration** | `0x0801F800 .. 0x0801FFFF` | 2 KB | Original 3-point calibration (`140 / 240 / 340 °C`, read-only) |

Detailed reverse-engineering & hardware documentation:
- [docs/HARDWARE_REFERENCE.md](docs/HARDWARE_REFERENCE.md) — Complete GPIO pinout, ST7735S init sequence, `CH224K` truth table & ADC/heater details
- [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) — Ghidra 12.1.4 decompilation overview (`231` functions from `V2.2.4` vs. `V2.1.1`)

---

## Creation Milestones

1. **Ghidra 12.1.4 Reverse Engineering:** Full decompilation of `APP_HS_02A_V2.2.4_261105.bin` (231 functions, 0 failed) and comparison against `V2.1.1`.
2. **`v0.1` (Safe Bring-Up):** First bare-metal `.bin` with exact `SystemInit` PLL clock port, `ST7735S` display, buttons, and `KXTJ3`/`MSA311` IMU (`PA8` locked `LOW`).
3. **`v0.2` – `v0.3`:** `CH224K` USB-PD switching (9–20 V), crosstalk-free `ADC_CH2`/`CH9` (`SAMPT=7` + dummy read), initial PI heater control & settings menu.
4. **`v0.4`:** FNIRSI-style split-panel UI with 7-segment digits and `[1][2][3]` preset boxes.
5. **`v0.5` / `v0.5.1`:** Hardware-PWM buzzer (`TIM2_CH1`), `Open-HS-02A-PRO` splash with smooth backlight fade-in, animated `→ [OK] ←` standby, button LEDs, red warning triangle, and flicker-free dirty-checked rendering.
6. **`v0.6.0` – `v1.0.0`:** Persistent Flash settings on `0x0801F000`, tuned PID controller, automated GitHub Releases packaging **`Open-HS-02A-PRO.zip`**, and official `v1.0.0` release.

---

## Download, Flashing & Building

### Flash Prebuilt Release (`Open-HS-02A-PRO.zip`)

1. Download **`Open-HS-02A-PRO.zip`** (or `APP_HS_02A_CUSTOM.bin`) from the [GitHub Releases](../../releases) page and extract it.
2. Power off the HS-02A and disconnect USB-C.
3. Hold the **OK** button and connect to your PC via a USB-C data cable (`BOOTLOADER` drive appears).
4. Copy `APP_HS_02A_CUSTOM.bin` to the root of the `BOOTLOADER` drive.
5. **Revert to Stock Firmware:** Enter the same `BOOTLOADER` mode and copy `APP_HS_02A_V2.2.4_261105.bin` onto `BOOTLOADER` (the 22 KB bootloader and `0x0801F800` factory calibration remain untouched).

### Build Locally (Windows / Linux)

Requires `arm-none-eabi-gcc` and `Node.js` (for [tools/pack_firmware.js](tools/pack_firmware.js)):

```powershell
.\build.ps1
```
*(Or `make` on Linux / CI.)*

Outputs `build/APP_HS_02A_CUSTOM.bin` with the 16-byte FNIRSI container header (`"bin\0"` + payload length). Every `v*` tag automatically builds and publishes `Open-HS-02A-PRO.zip` via [build.yml](.github/workflows/build.yml).
