#include "adc.h"
#include "n32g43x.h"

static uint16_t g_cal140 = 223U;
static uint16_t g_cal240 = 393U;
static uint16_t g_cal340 = 572U;

void adc_load_factory_cal(void)
{
    const uint32_t *cfg = (const uint32_t *)0x0801F800U;
    if (cfg[0] == 0x14U) {
        uint16_t c140 = (uint16_t)((cfg[0x16] & 0xFFFFU) - 0x7F21U);
        uint16_t c240 = (uint16_t)((cfg[0x17] & 0xFFFFU) - 0x7E77U);
        uint16_t c340 = (uint16_t)((cfg[0x18] & 0xFFFFU) - 0x7DC4U);
        if (c140 > 50U && c240 > c140 && c340 > c240 && c340 < 3500U) {
            g_cal140 = c140;
            g_cal240 = c240;
            g_cal340 = c340;
        }
    }
}

void adc_init(void)
{
    /* Enable ADC AHB clock + RCC_CFG2 prescalers (matching FUN_08007188 & FUN_080065e0) */
    RCC->AHBPCLKEN |= RCC_AHB_ADC;
    RCC->CFG2 = (RCC->CFG2 & 0xFFFC0E00U) | 0x00007004U;

    /* Analog inputs: PA1, PA2 (Tip), PB0, PB1 (VBUS) */
    gpio_config_pin(GPIOA, 1U, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, 0);
    gpio_config_pin(GPIOA, 2U, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, 0);
    gpio_config_pin(GPIOB, 0U, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, 0);
    gpio_config_pin(GPIOB, 1U, GPIO_MODE_ANALOG, GPIO_PUPD_NONE, 0);

    /* Reset ADC peripheral (matching FUN_08005cf0) */
    volatile uint32_t *ahbprst = (volatile uint32_t *)0x40021028U;
    *ahbprst |= RCC_AHB_ADC;
    *ahbprst &= ~RCC_AHB_ADC;

    /* Single independent mode, SW trigger, 12-bit, right-aligned (FUN_08005d80) */
    ADC->CTRL1 &= 0xFFF0FEFFU;
    ADC->CTRL2 = (ADC->CTRL2 & 0xFFF1F7FDU) | 0x000E0000U;
    ADC->RSEQ1 &= 0xFF0FFFFFU;

    /* Enable ADC (ADON) */
    ADC->CTRL2 |= 1U;
    for (volatile uint32_t i = 0; i < 600U; i++) { }

    /* Wait for VREF / RDY (CTRL3 bit 5 = 0x20) */
    for (uint32_t t = 0; t < 100000U && ((ADC->CTRL3 & 0x20U) == 0U); t++) { }

    /* Run calibration if CALFACT == 0 */
    if (ADC->CALFACT == 0U) {
        ADC->CTRL2 |= 4U; /* CAL */
        for (volatile uint32_t i = 0; i < 600U; i++) { }
        for (uint32_t t = 0; t < 100000U && (ADC->CALFACT == 0U && (ADC->CTRL2 & 4U) != 0U); t++) { }
    }

    adc_load_factory_cal();
}

static uint16_t adc_convert_once(void)
{
    /* Start SW conversion (EXTTRIG | SWSTART = 0x500000) */
    ADC->CTRL2 |= 0x00500000U;

    /* Wait for EOC (STS bit 1 = 0x2) */
    for (uint32_t t = 0; t < 100000U && ((ADC->STS & 2U) == 0U); t++) { }

    /* Clear EOC & STRT flags (matching FUN_08005c3e) */
    ADC->STS = ~(2U) & 0x7FU;
    ADC->STS = ~(0x10U) & 0x7FU;

    return (uint16_t)(ADC->DAT & 0xFFFFU);
}

uint16_t adc_read_channel(uint8_t ch)
{
    /* Set sample time = 7 (239.5 cycles) to eliminate high-impedance crosstalk */
    if (ch < 10U) {
        ADC->SAMPT2 = (ADC->SAMPT2 & ~(7U << (ch * 3U))) | (7U << (ch * 3U));
    } else {
        ADC->SAMPT1 = (ADC->SAMPT1 & ~(7U << ((ch - 10U) * 3U))) | (7U << ((ch - 10U) * 3U));
    }
    ADC->RSEQ3 = (ADC->RSEQ3 & ~0x1FU) | (ch & 0x1FU);

    /* 1 dummy conversion to flush sample-and-hold capacitor after mux switch */
    (void)adc_convert_once();
    return adc_convert_once();
}

uint32_t adc_read_vbus_mv(void)
{
    uint32_t sum = 0U;
    for (uint8_t i = 0; i < 8U; i++) {
        sum += adc_read_channel(ADC_CH_VBUS);
    }
    uint32_t avg = sum >> 3;
    return (avg * 3300UL * 11UL) / 4096UL;
}

float adc_raw_to_temp_c(uint16_t raw)
{
    /* Piecewise-linear interpolation matching V2.2.4 calibration points (140/240/340C) */
    if (raw <= g_cal140) {
        return 25.0f + ((float)raw * 115.0f) / (float)g_cal140;
    }
    if (raw < g_cal240) {
        return 140.0f + ((float)(raw - g_cal140) * 100.0f) / (float)(g_cal240 - g_cal140);
    }
    if (raw < g_cal340) {
        return 240.0f + ((float)(raw - g_cal240) * 100.0f) / (float)(g_cal340 - g_cal240);
    }
    return 340.0f + ((float)(raw - g_cal340) * 100.0f) / (float)(g_cal340 - g_cal240);
}
