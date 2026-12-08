# hs02a-custom-firmware (`HS-02A PRO — Open Edition`)

Open-source bare-metal C firmware for the **FNIRSI HS-02A** smart USB-PD soldering iron (`Nationstech N32G43x`, ARM Cortex-M4F, 128 KB Flash) — built from full Ghidra reverse engineering and live hardware verification.

| Boot Splash (`HS-02A PRO`) | Standby (`→ [OK] ←`) | Heating (`248 °C`) |
| :---: | :---: | :---: |
| ![Boot Splash](docs/screenshots/01_boot_splash.png) | ![Standby](docs/screenshots/02_standby_ok.png) | ![Heating](docs/screenshots/03_heating_active.png) |

| Ready (`330 °C`) | Settings Menu | Fault (`Low voltage`) |
| :---: | :---: | :---: |
| ![Ready](docs/screenshots/04_ready_stable.png) | ![Settings](docs/screenshots/05_settings_menu.png) | ![Fault](docs/screenshots/06_fault_low_voltage.png) |

---

## Features (`v0.6.x`)

- **Smooth Boot Splash & Flicker-Free UI:**
  - `HS-02A PRO / OPEN EDITION` boot splash with smooth `TIM1_CH3` backlight fade-in (zero white flash or uninitialized GRAM snow).
  - Animated `→ [OK] ←` standby screen with blue `OK` button LED (`PA13`/`PA14`).
  - FNIRSI-style split-panel main screen (large 7-segment live temperature, `°C`/`°F`, cyan power bar, `Set TEMP`, preset boxes `[1][2][3]`, live `DC:` voltage) with dirty-checked rendering for zero flicker.
- **PID Heater Control & Safety:**
  - Tuned **PID controller** (derivative-on-measurement + anti-windup) with VBUS-dependent power capping.
  - Heater (`PA8`) is hard-switched OFF with a `2 ms` settling delay before every `ADC_CH2` thermocouple read.
  - **Hardware protections:** `NO TIP` detection (`ADC >= 4000`), `Low voltage` (`VBUS < 6.0 V`), `OVERTEMP` (`> 465 °C`), `450 °C` setpoint cap, and active `IWDG` watchdog — faults show a red warning triangle with alert beeps.
- **Persistent Settings in Flash (`0x0801F000`):**
  - 13-item Settings Menu (`PD Volt`, `Preset 1..3`, `Max Power`, `Sleep Time`, `Sleep Temp`, `Temp Step`, `Brightness`, `Buzzer`, `Hand Mode`, `Unit`, `Exit`).
  - Changes are automatically saved to the dedicated Flash page **`0x0801F000`** (Magic `0x48533032` + checksum) when exiting the menu.
  - **Factory calibration** on **`0x0801F800`** is **never modified** and is read-only for the 3-point thermocouple calibration curve.
- **Fully Verified Peripherals:**
  - **ST7735S** `160×80` IPS via bitbang SPI (`PA3..PA7`, `PD15` power, `PD14` `TIM1_CH3` backlight PWM)
  - **Dual-IMU** (`MSA311 @ 0x62` / `KXTJ3 @ 0x0E`) via bitbang I²C (`PA9`/`PA10`) for auto-sleep & wake
  - **USB-PD (`CH224K`)** `9V / 12V / 15V / 20V` via `PB6`/`PB7`
  - **Hardware-PWM Buzzer** via `TIM2_CH1` (`PA15`, AF5) + Ready-Beep when reaching target temperature

---

## Button Controls

| Action | Function |
| :--- | :--- |
| **`OK` (short press)** | Toggle Standby ↔ Heating / Dismiss fault screen |
| **`OK` (long press, ~0.7 s)** | Open / close Settings Menu (auto-saves modified settings to Flash) |
| **`(-)` / `(+)` (short press)** | Decrease / increase target temperature by `Temp Step` *(auto-swaps in Left-Hand Mode)* |
| **`(-)` + `(+)` together** *or* **hold `(+)` (~0.5 s)** | Cycle through the 3 presets **`[1] → [2] → [3]`** |

---

## Memory Layout & Hardware Reference

| Region | Address Range | Size | Purpose |
| :--- | :--- | :--- | :--- |
| **Bootloader** | `0x08000000 .. 0x080057FF` | 22 KB | Stock FNIRSI USB-MSC Bootloader (untouched) |
| **Custom Firmware** | `0x08005800 .. 0x0801EFFF` | 102 KB | `hs02a-custom-firmware` (`SCB->VTOR = 0x08005800`, `_estack = 0x20002000`) |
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
5. **`v0.5` / `v0.5.1`:** Hardware-PWM buzzer (`TIM2_CH1`), `HS-02A PRO` splash with smooth backlight fade-in, animated `→ [OK] ←` standby, button LEDs, red warning triangle, and flicker-free dirty-checked rendering.
6. **`v0.6.0` – `v0.6.1`:** Persistent Flash settings on `0x0801F000`, tuned PID controller, and automated GitHub Releases packaging **`hs02a-custom-firmware.zip`**.

---

## Download, Flashing & Building

### Flash Prebuilt Release (`hs02a-custom-firmware.zip`)

1. Download **`hs02a-custom-firmware.zip`** (or `APP_HS_02A_CUSTOM.bin`) from the [GitHub Releases](../../releases) page and extract it.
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

Outputs `build/APP_HS_02A_CUSTOM.bin` with the 16-byte FNIRSI container header (`"bin\0"` + payload length). Every `v*` tag automatically builds and publishes `hs02a-custom-firmware.zip` via [build.yml](.github/workflows/build.yml).
