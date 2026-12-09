# FNIRSI HS-02A (`V2.2.4`) — Complete Ghidra C Decompilation

> [!NOTE]
> Generated using **Ghidra 12.1.4 Headless** (`ARM:LE:32:Cortex`, base address `0x08005800`) following the removal of the 16-byte container.
> - **V2.2.4 Total Export:** **231 functions** decompiled, **0 failures** (`12,900` lines of C code)
> - **V2.1.1 Sleep Comparison:** IMU & wake engine cross-referenced against `APP_HS_02A_V2.1.1_260112.bin`

---

## 1. System Architecture & Entry Point (`main` @ `0x0800A6E8`)

`main()` begins by setting `SCB->VTOR` (`0xE000ED08`) to `0x08005800`, enabling interrupts, loading `100` 32-bit words from flash page `0x0801F800` into SRAM at `0x200004B0`, and verifying the magic word `0x14` (`20`). The main loop then executes, handling watchdog resets (`FUN_080061d8`), flash persistence, error/protection flags, a temperature limit of **`450 °C`** (`0x1c2`), and a **24-state UI state machine** (implemented via a `switch` statement covering cases `0` through `0x17`). ```c
// Function: main @ 0x800a6e8 (excerpt)
*DAT_0800aa14 = DAT_0800aa10; // SCB->VTOR = 0x08005800
enableIRQinterrupts();
FUN_08007628();
flash_read_settings(DAT_0800aa1c, DAT_0800aa18, 100); // 0x0801F800 -> 0x200004B0
if (*DAT_0800aa18 != 0x14) { 
load_factory_defaults();
}
// ... hardware and display initialization ...
do { 
FUN_080061d8(); // IWDG Reload 
if (*(char *)((int)piVar2 + 0x5d) == '\x01') { 
flash_write_settings(DAT_0800aa1c, DAT_0800aa18, 100); 
*(undefined1 *)((int)piVar2 + 0x5d) = 0; 
} 
// Protection flags (0x25..0x27) & temperature limit (max 450 °C = 0x1c2) 
if (0x1c2 < *piVar2) { 
*piVar2 = 0x1c2; 
} 
// 24-state UI/menu dispatcher (0x00..0x17) 
switch ((char)piVar2[0x16]) { 
case '\0': FUN_0800af20(); break; // Main screen (incl. sleep_motion_check) 
// ... cases 1..0x17 ... 
}
} while (true);
```

---

## 2. Timer Interrupts (`TIM3_IRQHandler` & `TIM4_IRQHandler`)

### `TIM3_IRQHandler` (`0x08006908`) — Heating Control & Calibration
- Increments a counter from `0` to `99` (modulo `100`) stored at `*(byte *)(0x200003D8 + 0x20)`.
- At step `0x2C`: In normal operating mode, it calls `heater_pid_or_ctrl()` (`0x08009908`).
- In calibration mode (`state == 3`): At step `0x2E`, it performs a temperature measurement (`adc_read_temp()`, compared against `400.0 °C`) and, upon completion, saves the calibration data to `0x0801F800` via `flash_write_settings()`.

### `TIM4_IRQHandler` (`0x08006A08`) — 10-Slot System Tick & Low-Voltage Detection
- Distributes tasks using a 10-slot `switch(uVar7 % 10)` structure:
- **Slot `0`:** Handles button input, debouncing, and timeout timers. 
- **Slot `1` (every 10 ticks):** Measures the supply voltage via ADC channel `9` (`FUN_080096cc(9)`). If the voltage is below `6.0 V` (`DAT_08006bc8`) for **5 consecutive measurements** while in heating mode (`state == 2`), the low-voltage flag—located at `*(0x200003D8 + 0x26)`—is set to `1`. 
- **Slots `3` & `6`:** Serve as countdown timers for sleep/standby logic. 
- **Slot `5`:** Status blinking/LED control in standby mode (`state == 1`).

---

## 3. Dual IMU Driver & Sleep/Wake Engine (`V2.2.4` vs. `V2.1.1`)

### Hardware Driver (Bit-banging I²C)
1. **`imu_msa311_read` (`0x08006420`):** Accesses I²C address **`0xC4`/`0xC5` (7-bit `0x62`)**, reads `6` bytes starting from register `0x02` (`X_L`–`Z_H`), and sets the detection flag `*0x20000051 = 1`.
2. **`imu_kxtj3_read` (`0x080062E8`):** Fallback to I²C address **`0x1C`/`0x1D` (7-bit `0x0E`)**; checks bit 6 of register `0x1B` and reads 16-bit or 8-bit axis values ​​from registers `0x06`–`0x0B`.
3. **`imu_ema_filter` (`0x0800A550`):**
```c
void imu_ema_filter(float sample, float alpha, int axis) {
float *state = (float *)(DAT_0800a56c + axis * 4); 
*state = *state + (sample - *state) * alpha; // alpha = 0.05
}
```

### Comparison: `sleep_motion_check` (`V2.2.4` @ `0x08009710`) vs. `v211_sleep_motion_check` (`V2.1.1` @ `0x080095EC`)

| Aspect | `V2.1.1` (`0x080095EC`) | `V2.2.4` (`0x08009710`) |
| :--- | :--- | :--- |
| **Sensor Support** | Only `v211_imu_kxtj3_read` (`0x0E`) | Dual IMU: `imu_msa311_read` (`0x62`) or `imu_kxtj3_read` (`0x0E`) |
| **Raw Data Scaling** | `>> 3` (13-bit), software `double` conversion | `>> 4` (12-bit) × `1/1024.0` (`float`, hardware FPU) |
| **Filtering** | None (unfiltered single measurement) | EMA low-pass filter `imu_ema_filter(..., 0.05f, axis)` per axis |
| **Angle Calculation** | `atan2` using software `double` | `atan2` using hardware `float` with singularity protection (`< 1e-4` → `±90°`) |
| **Wake Trigger** | Immediate upon exceeding the angular difference | **2-sample debounce** (`*(byte *)(iVar2 + 2) == 2`) when `> 5.0°` | ---

## 4. Persistent Settings (`0x0801F800`, 128 KB Flash)

- **`flash_read_settings` (`0x0800CAE8`):** Copies `100` `uint32` words from `0x0801F800` into SRAM (`0x200004B0`).
- **`flash_write_settings` (`0x0800F254`):** Verifies `addr - 0x08000000 < 0x20000` (128 KB flash), erases the 2 KB page (`0x800`), and writes the SRAM struct back (using unlock keys `0x45670123` / `0xCDEF89AB` at `0x40022000`).
- **`load_factory_defaults` (`0x0800E73C`):** Initializes, among other things, the magic value `0x14` (`20`), Pres
