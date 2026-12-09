# FNIRSI HS-02A — Complete Hardware & Driver Reference

> [!NOTE]
> All information in this document is derived from static Ghidra C-decompilation of version **V2.2.4** (`APP_HS_02A_V2.2.4_261105.bin`) and direct hardware verification on the device. Observed register/pin values ​​are labeled as **Observation**, while inferred component names (e.g., `N32G43x`, `ST7735S`, `CH224K`) are labeled as **Inference**.

---

## 1. Complete GPIO Pinout (Observation)

On the `N32G43x`, `GPIOx + 0x18` (`PBSC`) corresponds to setting the pin `HIGH`, and `GPIOx + 0x28` (`PBC`) corresponds to resetting the pin `LOW`.

| Port & Pin | Bitmask | Function | Direction / Mode | Code Reference |
| :--- | :--- | :--- | :--- | :--- |
| **`PA1`** | `0x0002` | ADC Pin (Analog Input, Init) | Analog Input | `FUN_08007188` |
| **`PA2`** | `0x0004` | **Thermocouple ADC** (`ADC_CH2`) | Analog Input | `FUN_08007188`, `adc_read_temp` |
| **`PA3`** | `0x0008` | **LCD_RST** (Display Reset, active LOW) | Output Push-Pull | `FUN_0800c52c`, `FUN_0800c7b4` |
| **`PA4`** | `0x0010` | **LCD_CS** (Chip Select, active LOW) | Output push-pull | `FUN_0800c52c`, `FUN_0800c8e8` |
| **`PA5`** | `0x0020` | **LCD_SCK** (Bitbang-SPI Clock) | Output push-pull | `FUN_0800c52c`, `FUN_080066f4` |
| **`PA6`** | `0x0040` | **LCD_DC** (`0` = Command, `1` = Data) | Output push-pull | `FUN_0800c52c`, `FUN_0800c8e8` |
| **`PA7`** | `0x0080` | **LCD_MOSI** (Bitbang-SPI data, MSB first) | Output push-pull | `FUN_0800c52c`, `FUN_080066f4` |
| **`PA8`** | `0x0100` | **Heater PWM** (`TIM1_CH1`, AF2) | AF Push Pull | `FUN_0800a360`, `FUN_0800a410` |
| **`PA9`** | `0x0200` | **IMU I²C_SCL** (Bitbang-I²C) | Output Open Drain/PP | `FUN_08009cac`, `FUN_08009d64` |
| **`PA10`** | `0x0400` | **IMU I²C_SDA** (Bitbang-I²C) | Bidirectional | `FUN_08009cac`, `FUN_08009cf4` |
| **`PA13`** | `0x2000` | Status LED / OK button LED (standby) | Output push-pull | `FUN_08009a10`, `FUN_080085e8` |
| **`PA14`** | `0x4000` | Status LED / active LED (heating) | Output push-pull | `FUN_08009a10`, `FUN_080085e8` |
| **`PA15`** | `0x8000` | **Buzzer PWM** (`TIM2_CH1`, AF5) | AF Push Pull | `FUN_08007358` |
| **`PB0`** | `0x0001` | ADC pin (analog input, init) | Analog Input | `FUN_08007188` |
| **`PB1`** | `0x0002` | **VBUS Voltage ADC** (`ADC_CH9`) | Analog Input | `FUN_08007188`, `TIM4_IRQHandler` |
| **`PB3`** | `0x0008` | **Button: OK** (active LOW) | Input Pull Up | `FUN_0800a458`, `FUN_0800cb80` |
| **`PB4`** | `0x0010` | **Button: Left / Minus** (active LOW, depending on hand mode) | Input Pull Up | `FUN_0800a458`, `FUN_0800bb8c` |
| **`PB5`** | `0x0020` | **Button: Right / Plus** (active LOW, depending on hand mode) | Input Pull Up | `FUN_0800a458`, `FUN_0800a538` |
| **`PB6`** | `0x0040` | **USB-PD CFG3** (voltage selection) | Output push-pull | `FUN_08009a10`, `FUN_0800efe0` |
| **`PB7`** | `0x0080` | **USB-PD CFG2** (voltage selection) | Output push-pull | `FUN_08009a10`, `FUN_0800efe0` |
| **`PD14`** | `0x4000` | **Display Backlight PWM** (`TIM1_CH3`, AF2) | AF Push Pull | `FUN_0800a488` |
| **`PD15`** | `0x8000` | **LCD / System Power Enable** (set to LOW) | Output push-pull | `FUN_08009a10` |

---

## 2. Display subsystem (`ST7735S`, 160 × 80 IPS)

- **Controller (inference):** **ST7735S** (0.96" IPS, 16-bit RGB565, hardware inversion `0x21` active).
- **Control (observation):** Pure **software bitbang SPI** via `GPIOA` (`PA3..PA7`) in `FUN_080066f4` (MSB first, clock edge `PA5` LOW → HIGH per bit).
- **Init sequence (`FUN_0800c558`):** 
1. Reset (`PA3`): `LOW` → `HIGH` 
2. `0x11` (Sleep Out) 
3. `0x21` (Display Inversion On) 
4. Frame Rate & Power Setup: `0xB1` (`05 3A 3A`), `0xB2` (`05 3A 3A`), `0xB3` (`05 3A 3A 05 3A 3A`), `0xB4` (`03`), `0xC0` (`62 02 04`), `0xC1` (`C0`), `0xC2` (`0D 00`), `0xC3` (`8D 6A`), `0xC4` (`8D EE`), `0xC5` (`0E`) 
5. Gamma: `0xE0` / `0xE1` (16 bytes each) 
6. `0x3A` = `0x05` (16-bit RGB565), clear GRAM black, `0x29` (Display On)
- **Alignment / Hand mode (`FUN_0800d084`):**
- **Right-Hand:** `MADCTL (0x36) = 0xA8`, `col_offset = 1`, `row_offset = 26 (0x1A)`, `160 × 80`
- **Left-Hand:** `MADCTL (0x36) = 0x68`, `col_offset = 1`, `row_offset = 26 (0x1A)`, `160 × 80`
- **Backlight (`PD14`):** `TIM1_CH3` (`AF2`, `PSC = 15`, `ARR = 100`).

---

## 3. USB-PD Voltage Selection (Inferred: `CH224K`)

Controlled via **`PB7` (`0x80`)** and **`PB6` (`0x40`)** in `FUN_08009a10` (boot) and `FUN_0800efe0` (voltage menu):

| Selection (`pd_idx`) | Target Voltage | `PB7` | `PB6` |
| :--- | :--- | :--- | :--- |
| `0` | **9 V** | `0` (LOW) | `0` (LOW) |
| `1` | **12 V** | `0` (LOW) | `1` (HIGH) |
| `2` | **15 V** | `1` (HIGH) | `1` (HIGH) |
| `3` | **20 V** | `1` (HIGH) | `0` (LOW) |

*(Corresponds exactly to the `CH224K` truth table for `CFG2`/`CFG3` with `CFG1 = GND`.)*

---

## 4. Heater PWM, ADC & Safety Logic

- **Heater PWM (`FUN_0800a360` & `FUN_0800a410`):**
- Pin **`PA8`** (`TIM1_CH1`, `AF2`), `Prescaler = 15`, `Period (ARR) = 100`. 
- A duty cycle of `0` turns the heater completely off.
