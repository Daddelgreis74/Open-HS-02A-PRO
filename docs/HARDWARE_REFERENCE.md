# FNIRSI HS-02A — Vollständige Hardware- & Treiber-Referenz

> [!NOTE]
> Alle Angaben in diesem Dokument stammen aus der statischen Ghidra-C-Decompilierung von **V2.2.4** (`APP_HS_02A_V2.2.4_261105.bin`) sowie der direkten Hardware-Verifizierung auf dem Gerät. Beobachtete Register-/Pin-Werte sind als **Beobachtung**, abgeleitete Bauteilnamen (z. B. `N32G43x`, `ST7735S`, `CH224K`) als **Inferenz** gekennzeichnet.

---

## 1. Vollständiges GPIO-Pinout (Beobachtung)

Auf dem `N32G43x` entspricht `GPIOx + 0x18` (`PBSC`) dem Setzen (`HIGH`) und `GPIOx + 0x28` (`PBC`) dem Rücksetzen (`LOW`).

| Port & Pin | Bitmaske | Funktion | Richtung / Modus | Code-Referenz |
| :--- | :--- | :--- | :--- | :--- |
| **`PA1`** | `0x0002` | ADC-Pin (Analog-Eingang, Init) | Analog Input | `FUN_08007188` |
| **`PA2`** | `0x0004` | **Thermoelement-ADC** (`ADC_CH2`) | Analog Input | `FUN_08007188`, `adc_read_temp` |
| **`PA3`** | `0x0008` | **LCD_RST** (Display Reset, aktiv LOW) | Output Push-Pull | `FUN_0800c52c`, `FUN_0800c7b4` |
| **`PA4`** | `0x0010` | **LCD_CS** (Chip Select, aktiv LOW) | Output Push-Pull | `FUN_0800c52c`, `FUN_0800c8e8` |
| **`PA5`** | `0x0020` | **LCD_SCK** (Bitbang-SPI Clock) | Output Push-Pull | `FUN_0800c52c`, `FUN_080066f4` |
| **`PA6`** | `0x0040` | **LCD_DC** (`0` = Command, `1` = Data) | Output Push-Pull | `FUN_0800c52c`, `FUN_0800c8e8` |
| **`PA7`** | `0x0080` | **LCD_MOSI** (Bitbang-SPI Daten, MSB first) | Output Push-Pull | `FUN_0800c52c`, `FUN_080066f4` |
| **`PA8`** | `0x0100` | **Heizer-PWM** (`TIM1_CH1`, AF2) | AF Push-Pull | `FUN_0800a360`, `FUN_0800a410` |
| **`PA9`** | `0x0200` | **IMU I²C_SCL** (Bitbang-I²C) | Output Open-Drain/PP | `FUN_08009cac`, `FUN_08009d64` |
| **`PA10`** | `0x0400` | **IMU I²C_SDA** (Bitbang-I²C) | Bidirektional | `FUN_08009cac`, `FUN_08009cf4` |
| **`PA13`** | `0x2000` | Status-LED / OK-Tasten-LED (Standby) | Output Push-Pull | `FUN_08009a10`, `FUN_080085e8` |
| **`PA14`** | `0x4000` | Status-LED / Aktiv-LED (Heizen) | Output Push-Pull | `FUN_08009a10`, `FUN_080085e8` |
| **`PA15`** | `0x8000` | **Buzzer-PWM** (`TIM2_CH1`, AF5) | AF Push-Pull | `FUN_08007358` |
| **`PB0`** | `0x0001` | ADC-Pin (Analog-Eingang, Init) | Analog Input | `FUN_08007188` |
| **`PB1`** | `0x0002` | **VBUS-Spannungs-ADC** (`ADC_CH9`) | Analog Input | `FUN_08007188`, `TIM4_IRQHandler` |
| **`PB3`** | `0x0008` | **Taste: OK** (aktiv LOW) | Input Pull-Up | `FUN_0800a458`, `FUN_0800cb80` |
| **`PB4`** | `0x0010` | **Taste: Links / Minus** (aktiv LOW, je nach Hand-Mode) | Input Pull-Up | `FUN_0800a458`, `FUN_0800bb8c` |
| **`PB5`** | `0x0020` | **Taste: Rechts / Plus** (aktiv LOW, je nach Hand-Mode) | Input Pull-Up | `FUN_0800a458`, `FUN_0800a538` |
| **`PB6`** | `0x0040` | **USB-PD CFG3** (Spannungswahl) | Output Push-Pull | `FUN_08009a10`, `FUN_0800efe0` |
| **`PB7`** | `0x0080` | **USB-PD CFG2** (Spannungswahl) | Output Push-Pull | `FUN_08009a10`, `FUN_0800efe0` |
| **`PD14`** | `0x4000` | **Display-Backlight-PWM** (`TIM1_CH3`, AF2) | AF Push-Pull | `FUN_0800a488` |
| **`PD15`** | `0x8000` | **LCD / System Power Enable** (auf LOW gesetzt) | Output Push-Pull | `FUN_08009a10` |

---

## 2. Display-Subsystem (`ST7735S`, 160 × 80 IPS)

- **Controller (Inferenz):** **ST7735S** (0.96" IPS, 16-Bit RGB565, Hardware-Inversion `0x21` aktiv).
- **Ansteuerung (Beobachtung):** Reines **Software-Bitbang-SPI** über `GPIOA` (`PA3..PA7`) in `FUN_080066f4` (MSB first, Clock-Flanke `PA5` LOW → HIGH pro Bit).
- **Init-Sequenz (`FUN_0800c558`):**
  1. Reset (`PA3`): `LOW` → `HIGH`
  2. `0x11` (Sleep Out)
  3. `0x21` (Display Inversion On)
  4. Frame-Rate & Power-Setup: `0xB1` (`05 3A 3A`), `0xB2` (`05 3A 3A`), `0xB3` (`05 3A 3A 05 3A 3A`), `0xB4` (`03`), `0xC0` (`62 02 04`), `0xC1` (`C0`), `0xC2` (`0D 00`), `0xC3` (`8D 6A`), `0xC4` (`8D EE`), `0xC5` (`0E`)
  5. Gamma: `0xE0` / `0xE1` (je 16 Bytes)
  6. `0x3A` = `0x05` (16-Bit RGB565), GRAM schwarz löschen, `0x29` (Display On)
- **Ausrichtung / Hand-Mode (`FUN_0800d084`):**
  - **Right-Hand:** `MADCTL (0x36) = 0xA8`, `col_offset = 1`, `row_offset = 26 (0x1A)`, `160 × 80`
  - **Left-Hand:** `MADCTL (0x36) = 0x68`, `col_offset = 1`, `row_offset = 26 (0x1A)`, `160 × 80`
- **Backlight (`PD14`):** `TIM1_CH3` (`AF2`, `PSC = 15`, `ARR = 100`).

---

## 3. USB-PD-Spannungswahl (Inferenz: `CH224K`)

Gesteuert über **`PB7` (`0x80`)** und **`PB6` (`0x40`)** in `FUN_08009a10` (Boot) und `FUN_0800efe0` (Voltage-Menü):

| Auswahl (`pd_idx`) | Zielspannung | `PB7` | `PB6` |
| :--- | :--- | :--- | :--- |
| `0` | **9 V** | `0` (LOW) | `0` (LOW) |
| `1` | **12 V** | `0` (LOW) | `1` (HIGH) |
| `2` | **15 V** | `1` (HIGH) | `1` (HIGH) |
| `3` | **20 V** | `1` (HIGH) | `0` (LOW) |

*(Entspricht exakt der `CH224K`-Wahrheitstabelle für `CFG2`/`CFG3` bei `CFG1 = GND`.)*

---

## 4. Heizer-PWM, ADC & Sicherheitslogik

- **Heizer-PWM (`FUN_0800a360` & `FUN_0800a410`):**
  - Pin **`PA8`** (`TIM1_CH1`, `AF2`), `Prescaler = 15`, `Period (ARR) = 100`.
  - Duty Cycle `0` schaltet den Heizer komplett aus (zwingend vor jedem `ADC_CH2`-Read mit `2 ms` Settling).
- **Thermoelement-Messung (`adc_read_temp` @ `0x080073F0`):**
  - Liest **`ADC_CH2`** (`PA2`), `SAMPT = 7` (`239.5` Zyklen) und 1 Dummy-Conversion nach Kanalwechsel gegen Crosstalk mit `ADC_CH9`.
  - **3-Punkt-Kalibrierung** (`140 °C`, `240 °C`, `340 °C`) aus `0x0801F800` (`words[0x16..0x18]`, nur lesend).
- **Harte Sicherheitsabschaltungen:**
  1. **Max-Temperatur:** Zieltemperatur auf **`450 °C`** (`0x1C2`) begrenzt; Notabschaltung bei `> 465 °C`.
  2. **Open-Tip / Short-Check:** Ist der rohe `ADC_CH2`-Wert `>= 4000`, schaltet der Heizer sofort ab (`NO TIP`).
  3. **Low-Voltage:** Fällt `ADC_CH9` (`PB1`, Faktor `3.3 / 4096 * 11.0`) im Heizbetrieb 5× in Folge unter **`6.0 V`**, wird abgeschaltet (`Low voltage`).
  4. **Watchdog (`IWDG`):** Muss regelmäßig im `main()`-Loop zurückgesetzt werden, sonst Reset.

---

## 5. Dual-IMU-I²C & Speicherlayout

- **Bitbang-I²C:** `PA9 = SCL`, `PA10 = SDA`
  - **Primär-IMU (`MSA311`):** 7-Bit-Adresse **`0x62`**, Chip-ID `0x13` in Reg `0x01`, Init Reg `0x0F = 0x00`, `0x11 = 0x1E`, Achsen ab Reg `0x02`.
  - **Fallback-IMU (`KXTJ3-1057`):** 7-Bit-Adresse **`0x0E`**, Reg `0x1B` Bit 6 + Achsen `0x06..0x0B`.
- **Flash-Aufteilung (`N32G43x`, 128 KB Flash, Cortex-M4F):**
  - `0x08000000 .. 0x080057FF` (22 KB): **USB-MSC-Bootloader** (unberührt)
  - `0x08005800 .. 0x0801EFFF` (102 KB): **Custom-Firmware** (`SCB->VTOR = 0x08005800`)
  - `0x0801F000 .. 0x0801F7FF` (2 KB): **Custom-Settings-Page** (Magic `0x48533032`, Checksumme)
  - `0x0801F800 .. 0x0801FFFF` (2 KB): **Werks-Kalibrierung** (nur lesend!)
- **Container-Header:** 16 Bytes (`"bin\0"` + `uint32_le payload_len` + 8× `0x00`) + Payload + 12× `0x00` Trailer.
