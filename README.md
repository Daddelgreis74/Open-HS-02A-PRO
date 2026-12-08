# FNIRSI HS-02A Custom Firmware (Safe Starter Skeleton)

Minimales Open-Source-C-Grundgerüst für den **FNIRSI HS-02A** (`Nationstech N32G43x`, ARM Cortex-M4F).

> **Sicherheitshinweis:** In diesem Starter-Grundgerüst ist der Heizer-Pin (`PA8`) hart auf **LOW (AUS)** verriegelt. Es testet ausschließlich Display (`ST7735S`), Tasten (`PB3..PB5`) und Dual-IMU (`MSA311` / `KXTJ3`).

## Lokal bauen

```powershell
.\build.ps1
```

Erzeugt `build\APP_HS_02A_CUSTOM.bin` (inkl. 16-Byte FNIRSI-Container-Header ab `0x08005800`).

## Flashen & Zurücksetzen auf Original-Firmware

1. Gerät ausschalten und Stromversorgung trennen.
2. **OK-Taste** gedrückt halten und per USB-C-Datenkabel mit dem PC verbinden (`BOOTLOADER`-Laufwerk erscheint).
3. `build\APP_HS_02A_CUSTOM.bin` ins Stammverzeichnis von `BOOTLOADER` kopieren.
4. **Zurück zur Original-Firmware:** Gleichen Bootloader-Modus starten und `APP_HS_02A_V2.2.4_261105.bin` auf `BOOTLOADER` kopieren (der 22-KB-Bootloader `0x08000000..0x080057FF` wird von dieser Firmware nicht berührt).
