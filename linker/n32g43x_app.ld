/* Linker script for FNIRSI HS-02A (Nationstech N32G43x, 128 KB Flash, 32 KB RAM)
 * Bootloader occupies 0x08000000 .. 0x080057FF (22 KB).
 * Custom settings page occupies 0x0801F000 .. 0x0801F7FF (2 KB).
 * Factory calibration/settings page occupies 0x0801F800 .. 0x0801FFFF (2 KB).
 */

MEMORY
{
    FLASH (rx)  : ORIGIN = 0x08005800, LENGTH = 0x19800
    RAM   (rwx) : ORIGIN = 0x20000000, LENGTH = 0x02000
}

_estack = ORIGIN(RAM) + LENGTH(RAM);

ENTRY(Reset_Handler)

SECTIONS
{
    .isr_vector :
    {
        . = ALIGN(4);
        KEEP(*(.isr_vector))
        . = ALIGN(4);
    } > FLASH

    .text :
    {
        . = ALIGN(4);
        *(.text*)
        *(.rodata*)
        . = ALIGN(4);
    } > FLASH

    _sidata = LOADADDR(.data);

    .data :
    {
        . = ALIGN(4);
        _sdata = .;
        *(.data*)
        . = ALIGN(4);
        _edata = .;
    } > RAM AT > FLASH

    .bss :
    {
        . = ALIGN(4);
        _sbss = .;
        *(.bss*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = .;
    } > RAM

    /DISCARD/ :
    {
        *(.ARM.exidx*)
        *(.ARM.extab*)
    }
}
