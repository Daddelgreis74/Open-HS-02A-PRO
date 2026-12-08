# HS-02A PRO — Open Edition (Custom Firmware für FNIRSI HS-02A)

Freie Bare-Metal-C-Firmware für den smarten USB-PD-Lötkolben **FNIRSI HS-02A** (`Nationstech N32G43x`, ARM Cortex-M4F, 128 KB Flash) — entstanden durch vollständige Ghidra-Decompilierung und direkte Hardware-Verifizierung.

| Erster Hardware-Bring-Up (`v0.1` — Display + Dual-IMU) | Aktueller Boot-Splash (`HS-02A PRO — Open Edition`) |
| :---: | :---: |
| ![Erster Hardware-Bring-Up auf dem HS-02A](docs/images/bringup_v01_imu.jpg) | ![HS-02A PRO Boot-Splash](docs/images/hs02a_pro_splash.png) |

---

## Features (`v0.6.0`)

- **Flüssiger Boot-Splash & flimmerfreies UI:**
  - `HS-02A PRO / OPEN EDITION`-Startlogo mit sanftem `TIM1_CH3`-Backlight-Fade-In (ohne weißen Blitz oder uninitialisierte GRAM-Pixel).
  - Animierter `→ [OK] ←`-Standby-Screen mit blauer `OK`-Tasten-LED (`PA13`/`PA14`).
  - Split-Panel-Hauptansicht im FNIRSI-Stil (große 7-Segment-Temperaturanzeige, `°C`/`°F`, Cyan-Leistungsbalken, `Set TEMP`, Preset-Boxen `[1][2][3]`, Live-`DC:`-Spannung) mit Dirty-Check-Rendering (kein Flimmern).
- **PID-Heizregelung & Sicherheit:**
  - Abgestimmter **PID-Regler** (Derivative-on-Measurement + Anti-Windup) mit spannungsabhängigem Leistungs-Cap.
  - Vor jedem `ADC_CH2`-Read wird der Heizer (`PA8`) hart abgeschaltet (`2 ms` Settling-Zeit).
  - **Schutzfunktionen:** `NO TIP`-Erkennung (`ADC >= 4000`), `Low voltage` (`VBUS < 6.0 V`), `OVERTEMP` (`> 465 °C`), Ziel-Limit `450 °C` und aktiver `IWDG`-Watchdog — Fehler erscheinen als rotes Warndreieck mit Warnton.
- **Dauerhafte Einstellungen im Flash (`0x0801F000`):**
  - 13-teiliges Einstellungsmenü (`PD Volt`, `Preset 1..3`, `Max Power`, `Sleep Time`, `Sleep Temp`, `Temp Step`, `Brightness`, `Buzzer`, `Hand Mode`, `Unit`, `Exit`).
  - Alle Änderungen werden beim Verlassen des Menüs auf der reservierten Page **`0x0801F000`** (Magic `0x48533032` + Checksumme) gespeichert.
  - Die **Werks-Kalibrierung** auf **`0x0801F800`** bleibt **komplett unberührt** und wird nur lesend für die 3-Punkt-Thermoelement-Kennlinie genutzt.
- **Voll verifizierte Peripherie:**
  - **ST7735S** `160×80` IPS über Bitbang-SPI (`PA3..PA7`, `PD15` Power, `PD14` `TIM1_CH3` Backlight-PWM)
  - **Dual-IMU** (`MSA311 @ 0x62` / `KXTJ3 @ 0x0E`) über Bitbang-I²C (`PA9`/`PA10`) für Auto-Sleep & Wake
  - **USB-PD (`CH224K`)** `9V / 12V / 15V / 20V` über `PB6`/`PB7`
  - **Hardware-PWM-Buzzer** über `TIM2_CH1` (`PA15`, AF5) + Ready-Beep bei Erreichen der Zieltemperatur

---

## Tastenbelegung

| Aktion | Funktion |
| :--- | :--- |
| **`OK` (kurz)** | Standby ↔ Heizen umschalten / Fehler-Screen zurücksetzen |
| **`OK` (lang, ~0,7 s)** | Einstellungsmenü öffnen / schließen (speichert bei Änderungen automatisch in den Flash) |
| **`(-)` / `(+)` (kurz)** | Zieltemperatur um `Temp Step` verringern / erhöhen *(passt sich im Left-Hand-Mode automatisch an)* |
| **`(-)` + `(+)` gleichzeitig** *oder* **`(+)` (~0,5 s) halten** | Durch die 3 Speicherplätze **`[1] → [2] → [3]`** wechseln |

---

## Speicherlayout & Pinout

| Bereich | Adresse | Größe | Verwendung |
| :--- | :--- | :--- | :--- |
| **Bootloader** | `0x08000000 .. 0x080057FF` | 22 KB | Originaler FNIRSI USB-MSC-Bootloader (unberührt) |
| **Custom-Firmware** | `0x08005800 .. 0x0801EFFF` | 102 KB | Diese Firmware (`SCB->VTOR = 0x08005800`, `_estack = 0x20002000`) |
| **Custom-Settings** | `0x0801F000 .. 0x0801F7FF` | 2 KB | Persistente Benutzereinstellungen |
| **Werks-Kalibrierung** | `0x0801F800 .. 0x0801FFFF` | 2 KB | Originale 3-Punkt-Kalibrierung (`140 / 240 / 340 °C`, nur lesend) |

Weiterführende technische Dokumentation aus dem Reverse Engineering:
- [docs/HARDWARE_REFERENCE.md](docs/HARDWARE_REFERENCE.md) — Vollständiges GPIO-Pinout, Display-Init, `CH224K`-Wahrheitstabelle & ADC/Heizer-Details
- [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md) — Ghidra-12.1.4-Decompilierungsübersicht (`231` Funktionen aus `V2.2.4` vs. `V2.1.1`)

---

## Entstehungsgeschichte (Meilensteine)

1. **Ghidra 12.1.4 Reverse Engineering:** Komplette Decompilierung von `APP_HS_02A_V2.2.4_261105.bin` (231 Funktionen, 0 Fehler) und Vergleich gegen `V2.1.1`.
2. **`v0.1` (Safe Bring-Up):** Erstes eigenes `.bin` mit exakter `SystemInit`-Clock-Portierung, `ST7735S`-Display, Tasten und `KXTJ3`/`MSA311`-IMU (`PA8` hart auf `LOW`).
3. **`v0.2` – `v0.3`:** `CH224K` USB-PD-Umschaltung (9–20 V), `ADC_CH2`/`CH9` ohne Crosstalk (`SAMPT=7` + Dummy-Read), erster PI-Heizregler & Einstellungsmenü.
4. **`v0.4`:** Split-Panel-UI im FNIRSI-Stil mit 7-Segment-Ziffern und `[1][2][3]`-Speicherplätzen.
5. **`v0.5` / `v0.5.1`:** Hardware-PWM-Buzzer (`TIM2_CH1`), `HS-02A PRO`-Splash mit sanftem Backlight-Fade-In, animierter `→ [OK] ←`-Standby, Tasten-LEDs, rotes Warndreieck und flimmerfreies Dirty-Check-Rendering.
6. **`v0.6.0`:** Persistentes Flash-Speichern auf `0x0801F000`, abgestimmter PID-Regler und GitHub-Actions-CI/Release-Pipeline.

---

## Bauen & Flashen

### Lokal bauen (Windows / Linux)

Benötigt `arm-none-eabi-gcc` und `Node.js` (für [tools/pack_firmware.js](tools/pack_firmware.js)):

```powershell
.\build.ps1
```
*(Unter Linux/CI alternativ `make`.)*

Erzeugt `build/APP_HS_02A_CUSTOM.bin` inkl. 16-Byte-FNIRSI-Container-Header (`"bin\0"` + Payload-Länge). Bei jedem Git-Tag `v*` baut [build.yml](.github/workflows/build.yml) das fertige Binary automatisch als GitHub-Release.

### Flashen & Zurücksetzen auf Original-Firmware

1. Gerät ausschalten und Stromversorgung trennen.
2. **OK-Taste** gedrückt halten und per USB-C-Datenkabel mit dem PC verbinden (`BOOTLOADER`-Laufwerk erscheint).
3. `APP_HS_02A_CUSTOM.bin` ins Stammverzeichnis von `BOOTLOADER` kopieren.
4. **Zurück zur Original-Firmware:** Gleichen Bootloader-Modus starten und `APP_HS_02A_V2.2.4_261105.bin` auf `BOOTLOADER` kopieren (der 22-KB-Bootloader `0x08000000..0x080057FF` und die Werkskalibrierung `0x0801F800` bleiben unberührt).
