#include "hardware.h"
#include "n32g43x.h"

#define PIN_HEATER_PA8  8U
#define PIN_BUZZER_PA15 15U
#define PIN_PD_CFG3_PB6 6U
#define PIN_PD_CFG2_PB7 7U

void heater_init(void)
{
    /* Ensure TIM1 clock & AFIO are enabled; preserve TIM1_CH3 (PD14 backlight) */
    RCC->APB2PCLKEN |= (RCC_APB2_AFIO | RCC_APB2_IOPA | RCC_APB2_TIM1);

    TIM1->PSC    = 15U;
    TIM1->AR     = 100U;
    TIM1->CCMOD1 = (TIM1->CCMOD1 & ~0x0073U) | 0x0060U; /* CH1 PWM Mode 1 */
    TIM1->CCDAT1 = 0U;                                   /* Heater OFF */
    TIM1->CCEN   = (TIM1->CCEN & ~0x000FU) | 0x0001U;    /* CC1EN */
    TIM1->BKDT  |= 0x8000U;                              /* MOE */
    TIM1->CTRL1 |= 1U;                                   /* CNTEN */

    /* Configure PA8 as TIM1_CH1 (AF2) */
    gpio_set_af(GPIOA, PIN_HEATER_PA8, 2U);
    gpio_config_pin(GPIOA, PIN_HEATER_PA8, GPIO_MODE_AF, GPIO_PUPD_NONE, 0);
}

void heater_set_duty(uint8_t duty)
{
    if (duty > 95U) {
        duty = 95U;
    }
    TIM1->CCDAT1 = (uint32_t)duty;
}

void heater_off(void)
{
    TIM1->CCDAT1 = 0U;
}

void backlight_set_percent(uint8_t pct)
{
    if (pct < 20U)  pct = 20U;
    if (pct > 100U) pct = 100U;
    TIM1->CCDAT3 = (uint32_t)pct;
}

void backlight_fade_in(uint8_t target_pct)
{
    if (target_pct < 20U)  target_pct = 20U;
    if (target_pct > 100U) target_pct = 100U;
    for (uint8_t p = 0U; p < target_pct; p = (uint8_t)(p + 5U)) {
        TIM1->CCDAT3 = (uint32_t)p;
        delay_ms(10);
    }
    TIM1->CCDAT3 = (uint32_t)target_pct;
}

void usb_pd_set_voltage(uint8_t idx)
{
    /* Verified CH224K truth table from FUN_08009a10 & FUN_0800efe0 */
    switch (idx & 3U) {
    case 0U: /* 9V */
        gpio_low(GPIOB, PIN_PD_CFG2_PB7);
        gpio_low(GPIOB, PIN_PD_CFG3_PB6);
        break;
    case 1U: /* 12V */
        gpio_low(GPIOB, PIN_PD_CFG2_PB7);
        gpio_high(GPIOB, PIN_PD_CFG3_PB6);
        break;
    case 2U: /* 15V */
        gpio_high(GPIOB, PIN_PD_CFG2_PB7);
        gpio_high(GPIOB, PIN_PD_CFG3_PB6);
        break;
    case 3U: /* 20V */
        gpio_high(GPIOB, PIN_PD_CFG2_PB7);
        gpio_low(GPIOB, PIN_PD_CFG3_PB6);
        break;
    }
}

void led_set_mode(uint8_t mode)
{
    switch (mode) {
    case LED_MODE_STANDBY:
        gpio_high(GPIOA, 13U);
        gpio_low(GPIOA, 14U);
        break;
    case LED_MODE_ACTIVE:
        gpio_low(GPIOA, 13U);
        gpio_high(GPIOA, 14U);
        break;
    case LED_MODE_ALL:
        gpio_high(GPIOA, 13U);
        gpio_high(GPIOA, 14U);
        break;
    default:
        gpio_low(GPIOA, 13U);
        gpio_low(GPIOA, 14U);
        break;
    }
}

void buzzer_init(void)
{
    /* Exact V2.2.4 FUN_08007358 hardware PWM setup: TIM2_CH1 on PA15 (AF5) */
    RCC->APB1PCLKEN |= RCC_APB1_TIM2;
    RCC->APB2PCLKEN |= (RCC_APB2_AFIO | RCC_APB2_IOPA);

    gpio_set_af(GPIOA, PIN_BUZZER_PA15, 5U);
    gpio_config_pin(GPIOA, PIN_BUZZER_PA15, GPIO_MODE_AF, GPIO_PUPD_NONE, 0U);

    TIM2->PSC    = 31U;
    TIM2->AR     = 250U;
    TIM2->CCMOD1 = (TIM2->CCMOD1 & ~0x00FFU) | 0x0068U; /* CH1 PWM Mode 1 + OC1PEN */
    TIM2->CCDAT1 = 0U;                                   /* Silent */
    TIM2->CCEN   = (TIM2->CCEN & ~0x000FU) | 0x0001U;    /* CC1EN */
    TIM2->CTRL1 |= 0x0081U;                              /* ARPEN | CNTEN */
}

void buzzer_tone(uint16_t freq_hz, uint16_t ms)
{
    if (freq_hz < 1000U) freq_hz = 1000U;
    if (freq_hz > 6000U) freq_hz = 6000U;
    uint32_t ar = 1000000U / (uint32_t)freq_hz;
    TIM2->AR     = ar;
    TIM2->CCDAT1 = ar >> 1;
    TIM2->CNT    = 0U;
    delay_ms(ms);
    TIM2->CCDAT1 = 0U;
    TIM2->AR     = 250U;
}

void buzzer_beep(uint16_t ms)
{
    TIM2->AR     = 250U;
    TIM2->CCDAT1 = 125U; /* 50% duty at ~4 kHz */
    TIM2->CNT    = 0U;
    delay_ms(ms);
    TIM2->CCDAT1 = 0U;
}

void buzzer_jingle(uint8_t id)
{
    switch (id) {
    case JINGLE_BOOT:
        buzzer_tone(2000U, 35U);
        delay_ms(20U);
        buzzer_tone(2800U, 45U);
        break;
    case JINGLE_READY:
        buzzer_tone(2400U, 35U);
        delay_ms(25U);
        buzzer_tone(3200U, 40U);
        delay_ms(25U);
        buzzer_tone(4000U, 65U);
        break;
    case JINGLE_BOOST:
        buzzer_tone(2600U, 30U);
        delay_ms(20U);
        buzzer_tone(3600U, 55U);
        break;
    case JINGLE_WARN:
        buzzer_tone(1800U, 70U);
        delay_ms(50U);
        buzzer_tone(1300U, 90U);
        break;
    case JINGLE_SAVE:
        buzzer_tone(3000U, 25U);
        delay_ms(25U);
        buzzer_tone(3800U, 40U);
        break;
    default:
        buzzer_beep(30U);
        break;
    }
}

void iwdg_init(void)
{
    IWDG->KEY    = 0x5555U;
    IWDG->PREDIV = 3U;      /* /32 prescaler */
    IWDG->RELV   = 0x0A00U; /* ~2.0s timeout */
    IWDG->KEY    = 0xAAAAU;
    IWDG->KEY    = 0xCCCCU; /* Start IWDG */
}

void iwdg_feed(void)
{
    IWDG->KEY = 0xAAAAU;
}
