#include <stdint.h>
#include "n32g43x.h"

extern uint32_t _estack;
extern uint32_t _sidata;
extern uint32_t _sdata;
extern uint32_t _edata;
extern uint32_t _sbss;
extern uint32_t _ebss;

extern int main(void);

static volatile uint32_t g_systick_ms = 0;

void SysTick_Handler(void)
{
    g_systick_ms++;
}

uint32_t millis(void)
{
    return g_systick_ms;
}

void delay_ms(uint32_t ms)
{
    /* Calibrated busy-wait for ~64 MHz PLL HCLK without requiring interrupts */
    for (uint32_t m = 0; m < ms; m++) {
        for (volatile uint32_t i = 0; i < 7100U; i++) {
            __asm volatile ("nop");
        }
    }
}

void Default_Handler(void)
{
    /* Failsafe: immediately cut heater PWM and force PA8 LOW if fault occurs */
    TIM1->CCDAT1 = 0U;
    GPIOA->PBC = (1U << 8);
    while (1) {
        __asm volatile ("wfi");
    }
}

/* Ported register-for-register from V2.2.4 SystemInit (0x0800682C) + 0x08006758 + 0x08005de0 */
static void system_init_n32g43x(void)
{
    volatile uint32_t *rcc   = (volatile uint32_t *)0x40021000U;
    volatile uint32_t *pwr   = (volatile uint32_t *)0x40007000U;
    volatile uint32_t *afec  = (volatile uint32_t *)0x40001820U;
    volatile uint32_t *flash = (volatile uint32_t *)0x40022000U;

    /* Enable FPU (CP10 & CP11 full access) */
    SCB_CPACR |= 0x00F00000U;
    __asm volatile ("dsb");
    __asm volatile ("isb");

    /* Reset RCC to known state */
    rcc[9] |= 0x04U;          /* Enable HSI */
    rcc[1] &= 0xF8FFC000U;    /* Clear CFG */
    rcc[0] &= 0xFEF6FFFFU;    /* Clear HSEON, CSSON, PLLON */
    rcc[0] &= 0xFFFBFFFFU;    /* Clear HSEBP */
    rcc[1] &= 0x0700FFFFU;    /* Clear PLLSRC, PLLXTPRE, PLLMULFCT */
    rcc[11] = 0x7000U;
    rcc[12] = 0x3800U;
    rcc[13] = 0U;
    rcc[16] = 0U;
    rcc[2]  = 0x04BF8000U;    /* Clear CLKINT */
    rcc[7] |= 0x10000000U;    /* PWREN */

    if ((int)(pwr[0] << 21) < 0) {
        *afec = (*afec & 0xFDFFFFFFU) | 0x02000000U;
    }

    *flash |= 0x90U;
    if ((int)(*flash << 23) < 0) {
        *flash &= 0xFFFFFDFFU;
    }

    /* Configure HSI + PLL (FUN_08006758 + FUN_08005de0) */
    rcc[0] |= 1U;
    uint32_t timeout = 0;
    while (((int)(rcc[0] << 30) >= 0) && (++timeout < 0x500U)) { }

    if ((int)(rcc[0] << 30) < 0) {
        /* FUN_08005de0 */
        for (uint32_t t = 0x659U; t > 0U && ((int)(pwr[4] << 30) >= 0); t--) { }
        *afec = (*afec & 0xFDFFFFFFU) | 0x02000000U;
        pwr[0] = (pwr[0] & 0xFFFFF9FFU) | 0x400U;
        for (uint32_t t = 0x659U; t > 0U && ((int)(pwr[4] << 30) < 0); t--) { }
        for (uint32_t t = 0x659U; t > 0U && ((int)(pwr[4] << 30) >= 0); t--) { }

        /* Flash latency & prefetch */
        *flash = (*flash & 0xFFFFFFFCU) | 1U;
        rcc[1] |= 0x2000U;
        rcc[1] |= 0x0500U;
        rcc[1] &= 0xF7C0FFFFU;
        rcc[16] &= 0xFFFFFFFCU;
        rcc[1] |= 0x180000U;
        rcc[16] |= 1U;
        rcc[0] |= 0x01000000U; /* PLLON */
        for (uint32_t t = 0x10000U; t > 0U && ((int)(rcc[0] << 6) >= 0); t--) { }
        rcc[1] = (rcc[1] & 0xFFFFFFFCU) | 3U; /* SW = PLL */
        for (uint32_t t = 0x10000U; t > 0U && (((rcc[1] & 0xFU) >> 2) != 3U); t--) { }
    }
}

void Reset_Handler(void)
{
    __asm volatile ("cpsid i");

    /* 0. Clear any leftover bootloader NVIC interrupts & SysTick */
    SYSTICK_CTRL = 0U;
    for (uint32_t i = 0; i < 3U; i++) {
        NVIC_ICER[i] = 0xFFFFFFFFU;
        NVIC_ICPR[i] = 0xFFFFFFFFU;
    }

    /* 1. Exact V2.2.4 SystemInit (RCC/PWR/AFEC/FLASH/FPU/PLL) */
    system_init_n32g43x();

    /* 2. Relocate vector table to application base 0x08005800 */
    SCB_VTOR = 0x08005800U;

    /* 3. Copy .data from FLASH to RAM */
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) {
        *dst++ = *src++;
    }

    /* 4. Zero .bss */
    dst = &_sbss;
    while (dst < &_ebss) {
        *dst++ = 0U;
    }

    main();

    while (1) {
        __asm volatile ("wfi");
    }
}

void NMI_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void HardFault_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void MemManage_Handler(void)  __attribute__((weak, alias("Default_Handler")));
void BusFault_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void UsageFault_Handler(void) __attribute__((weak, alias("Default_Handler")));
void SVC_Handler(void)        __attribute__((weak, alias("Default_Handler")));
void DebugMon_Handler(void)   __attribute__((weak, alias("Default_Handler")));
void PendSV_Handler(void)     __attribute__((weak, alias("Default_Handler")));

__attribute__((section(".isr_vector"), used))
const uint32_t vector_table[82] = {
    (uint32_t)&_estack,
    (uint32_t)Reset_Handler,
    (uint32_t)NMI_Handler,
    (uint32_t)HardFault_Handler,
    (uint32_t)MemManage_Handler,
    (uint32_t)BusFault_Handler,
    (uint32_t)UsageFault_Handler,
    0, 0, 0, 0,
    (uint32_t)SVC_Handler,
    (uint32_t)DebugMon_Handler,
    0,
    (uint32_t)PendSV_Handler,
    (uint32_t)SysTick_Handler,
    /* External IRQs 0..65 */
    [16 ... 81] = (uint32_t)Default_Handler
};
