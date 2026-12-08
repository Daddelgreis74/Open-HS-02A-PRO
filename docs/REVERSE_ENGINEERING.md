# FNIRSI HS-02A (`V2.2.4`) — Vollständige Ghidra C-Decompilierung

> [!NOTE]
> Erstellt mit **Ghidra 12.1.4 Headless** (`ARM:LE:32:Cortex`, Basisadresse `0x08005800`) nach Entfernen des 16-Byte-Containers.
> - **V2.2.4 Gesamt-Export:** **231 Funktionen** decompiliert, **0 fehlgeschlagen** (`12.900` Zeilen C-Code)
> - **V2.1.1 Sleep-Vergleich:** Abgleich der IMU- & Wake-Engine gegen `APP_HS_02A_V2.1.1_260112.bin`

---

## 1. Systemarchitektur & Einstieg (`main` @ `0x0800A6E8`)

`main()` setzt zunächst `SCB->VTOR` (`0xE000ED08`) auf `0x08005800`, aktiviert Interrupts, lädt `100` 32-Bit-Wörter aus Flash-Page `0x0801F800` nach SRAM `0x200004B0` und prüft das Magic-Word `0x14` (`20`). Danach läuft die Hauptschleife mit Watchdog-Reset (`FUN_080061d8`), Flash-Persistenz, Fehler-/Schutzflags, Temperatur-Begrenzung auf maximal **`450 °C`** (`0x1c2`) und einer **24-stufigen UI-State-Machine** (`switch` über `case 0..0x17`).

```c
// Function: main @ 0x800a6e8 (Auszug)
*DAT_0800aa14 = DAT_0800aa10; // SCB->VTOR = 0x08005800
enableIRQinterrupts();
FUN_08007628();
flash_read_settings(DAT_0800aa1c, DAT_0800aa18, 100); // 0x0801F800 -> 0x200004B0
if (*DAT_0800aa18 != 0x14) {
  load_factory_defaults();
}
// ... Hardware- und Display-Initialisierung ...
do {
  FUN_080061d8(); // IWDG Reload
  if (*(char *)((int)piVar2 + 0x5d) == '\x01') {
    flash_write_settings(DAT_0800aa1c, DAT_0800aa18, 100);
    *(undefined1 *)((int)piVar2 + 0x5d) = 0;
  }
  // Schutzflags (0x25..0x27) & Temperatur-Limit (max 450 °C = 0x1c2)
  if (0x1c2 < *piVar2) {
    *piVar2 = 0x1c2;
  }
  // 24-State UI/Menü-Dispatcher (0x00..0x17)
  switch ((char)piVar2[0x16]) {
    case '\0': FUN_0800af20(); break; // Hauptscreen (inkl. sleep_motion_check)
    // ... cases 1..0x17 ...
  }
} while (true);
```

---

## 2. Timer-Interrupts (`TIM3_IRQHandler` & `TIM4_IRQHandler`)

### `TIM3_IRQHandler` (`0x08006908`) — Heizregelung & Kalibrierung
- Zählt `0..99` modulo `100` (`*(byte *)(0x200003D8 + 0x20)`).
- Bei Schritt `0x2C`: Ruft im normalen Betriebsmodus `heater_pid_or_ctrl()` (`0x08009908`) auf.
- Im Kalibriermodus (`state == 3`): Führt bei `0x2E` eine Temperaturmessung durch (`adc_read_temp()`, Vergleich gegen `400.0 °C`) und speichert bei Abschluss über `flash_write_settings()` die Kalibrierdaten nach `0x0801F800`.

### `TIM4_IRQHandler` (`0x08006A08`) — 10-Slot-System-Tick & Low-Voltage-Erkennung
- Verteilt Aufgaben über ein 10-Slot-`switch(uVar7 % 10)`:
  - **Slot `0`:** Tasten-/Entprell- und Timeout-Timer.
  - **Slot `1` (alle 10 Ticks):** Misst über ADC-Kanal `9` (`FUN_080096cc(9)`) die Versorgungsspannung. Liegt sie im Heizmodus (`state == 2`) bei **5 aufeinanderfolgenden Messungen** unter `6.0 V` (`DAT_08006bc8`), wird das Low-Voltage-Flag `*(0x200003D8 + 0x26) = 1` gesetzt.
  - **Slot `3` & `6`:** Countdown-Timer für Sleep/Standby-Logik.
  - **Slot `5`:** Status-Blink/LED-Steuerung im Standby (`state == 1`).

---

## 3. Dual-IMU-Treiber & Sleep-/Wake-Engine (`V2.2.4` vs. `V2.1.1`)

### Hardware-Treiber (Bitbang-I²C)
1. **`imu_msa311_read` (`0x08006420`):** Spricht I²C-Adresse **`0xC4`/`0xC5` (7-Bit `0x62`)** an, liest `6` Bytes ab Register `0x02` (`X_L..Z_H`) und setzt das Erkennungsflag `*0x20000051 = 1`.
2. **`imu_kxtj3_read` (`0x080062E8`):** Fallback auf I²C-Adresse **`0x1C`/`0x1D` (7-Bit `0x0E`)**, prüft Register `0x1B` Bit 6 und liest 16-Bit- bzw. 8-Bit-Achsenwerte aus `0x06..0x0B`.
3. **`imu_ema_filter` (`0x0800A550`):**
   ```c
   void imu_ema_filter(float sample, float alpha, int axis) {
     float *state = (float *)(DAT_0800a56c + axis * 4);
     *state = *state + (sample - *state) * alpha; // alpha = 0.05
   }
   ```

### Vergleich: `sleep_motion_check` (`V2.2.4` @ `0x08009710`) vs. `v211_sleep_motion_check` (`V2.1.1` @ `0x080095EC`)

| Aspekt | `V2.1.1` (`0x080095EC`) | `V2.2.4` (`0x08009710`) |
| :--- | :--- | :--- |
| **Sensor-Support** | Nur `v211_imu_kxtj3_read` (`0x0E`) | Dual-IMU: `imu_msa311_read` (`0x62`) oder `imu_kxtj3_read` (`0x0E`) |
| **Rohdaten-Skalierung** | `>> 3` (13-Bit), Software-`double`-Konvertierung | `>> 4` (12-Bit) × `1/1024.0` (`float`, Hardware-FPU) |
| **Filterung** | Keine (ungefilterte Einzelmessung) | EMA-Tiefpass `imu_ema_filter(..., 0.05f, axis)` pro Achse |
| **Winkelberechnung** | `atan2` in Software-`double` | `atan2` in Hardware-`float` mit Singularitätsschutz (`< 1e-4` → `±90°`) |
| **Wake-Trigger** | Sofort bei Überschreiten der Winkeldifferenz | **2-Sample-Debounce** (`*(byte *)(iVar2 + 2) == 2`) bei `> 5.0°` |

---

## 4. Persistente Einstellungen (`0x0801F800`, 128-KB-Flash)

- **`flash_read_settings` (`0x0800CAE8`):** Kopiert `100` `uint32`-Wörter aus `0x0801F800` ins SRAM (`0x200004B0`).
- **`flash_write_settings` (`0x0800F254`):** Prüft `addr - 0x08000000 < 0x20000` (128 KB Flash), löscht die 2-KB-Page (`0x800`) und schreibt das SRAM-Struct zurück (Unlock-Keys `0x45670123` / `0xCDEF89AB` auf `0x40022000`).
- **`load_factory_defaults` (`0x0800E73C`):** Initialisiert u. a. Magic `0x14` (`20`), Preset-Temperaturen `300 °C`, `330 °C` (`0x14a`), `360 °C` (`0x168`), Sleep-Temperatur `100 °C`, aktive Zieltemperatur `350 °C` (`0x15e`) und Kalibrier-Offsets `0x8000`.
