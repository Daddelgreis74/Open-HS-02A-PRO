#include "st7735s.h"
#include "n32g43x.h"
#include "font5x7.h"

/* Verified bitbang SPI pins on GPIOA */
#define PIN_LCD_RST   3U
#define PIN_LCD_CS    4U
#define PIN_LCD_SCK   5U
#define PIN_LCD_DC    6U
#define PIN_LCD_MOSI  7U

/* Power & Backlight on GPIOD */
#define PIN_BL_EN     14U
#define PIN_PWR_EN    15U

static inline void spi_write_byte(uint8_t b)
{
    for (uint8_t i = 0; i < 8; i++) {
        if (b & 0x80U) {
            GPIOA->PBSC = (1U << PIN_LCD_MOSI);
        } else {
            GPIOA->PBC = (1U << PIN_LCD_MOSI);
        }
        GPIOA->PBC  = (1U << PIN_LCD_SCK);
        __asm volatile ("nop\nnop\nnop\nnop");
        GPIOA->PBSC = (1U << PIN_LCD_SCK);
        __asm volatile ("nop\nnop\nnop\nnop");
        b <<= 1;
    }
}

static void lcd_cmd(uint8_t cmd)
{
    GPIOA->PBC = (1U << PIN_LCD_CS);
    GPIOA->PBC = (1U << PIN_LCD_DC);
    spi_write_byte(cmd);
    GPIOA->PBSC = (1U << PIN_LCD_CS);
}

static void lcd_data(uint8_t data)
{
    GPIOA->PBC  = (1U << PIN_LCD_CS);
    GPIOA->PBSC = (1U << PIN_LCD_DC);
    spi_write_byte(data);
    GPIOA->PBSC = (1U << PIN_LCD_CS);
}

static void lcd_set_window(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    /* ST7735S 160x80 IPS panel offsets: col_offset = 1, row_offset = 26 */
    uint16_t cx0 = x0 + 1U;
    uint16_t cx1 = x1 + 1U;
    uint16_t ry0 = y0 + 26U;
    uint16_t ry1 = y1 + 26U;

    lcd_cmd(0x2AU);
    lcd_data((uint8_t)(cx0 >> 8));
    lcd_data((uint8_t)(cx0 & 0xFFU));
    lcd_data((uint8_t)(cx1 >> 8));
    lcd_data((uint8_t)(cx1 & 0xFFU));

    lcd_cmd(0x2BU);
    lcd_data((uint8_t)(ry0 >> 8));
    lcd_data((uint8_t)(ry0 & 0xFFU));
    lcd_data((uint8_t)(ry1 >> 8));
    lcd_data((uint8_t)(ry1 & 0xFFU));

    lcd_cmd(0x2CU);
}

void st7735_set_rotation(uint8_t left_hand)
{
    lcd_cmd(0x36U);
    lcd_data(left_hand ? 0x68U : 0xA8U);
}

static void backlight_tim1_ch3_init(void)
{
    /* Ported from FUN_0800a488: TIM1_CH3 on PD14 (AF2) */
    RCC->APB2PCLKEN |= (RCC_APB2_AFIO | RCC_APB2_IOPD | RCC_APB2_TIM1);
    gpio_set_af(GPIOD, PIN_BL_EN, 2U);
    gpio_config_pin(GPIOD, PIN_BL_EN, GPIO_MODE_AF, GPIO_PUPD_NONE, 0);

    TIM1->PSC    = 15U;
    TIM1->AR     = 100U;
    TIM1->EVTGEN = 1U;
    TIM1->CCMOD2 = (TIM1->CCMOD2 & ~0x0073U) | 0x0060U; /* CH3 PWM Mode 1 */
    TIM1->CCDAT3 = 0U;                                   /* Keep backlight OFF during init */
    TIM1->CCEN   = (TIM1->CCEN & ~0x0F00U) | 0x0500U;    /* CC3EN | CC3NEN */
    TIM1->BKDT  |= 0x8000U;                              /* MOE */
    TIM1->CTRL1 |= 1U;                                   /* CNTEN */
}

void st7735_init(void)
{
    /* Enable LCD power (PD15 LOW) and TIM1_CH3 backlight (PD14 AF2) */
    gpio_config_pin(GPIOD, PIN_PWR_EN, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_low(GPIOD, PIN_PWR_EN);
    delay_ms(50);
    backlight_tim1_ch3_init();

    for (uint32_t p = PIN_LCD_RST; p <= PIN_LCD_MOSI; p++) {
        gpio_config_pin(GPIOA, p, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    }
    gpio_high(GPIOA, PIN_LCD_CS);
    gpio_high(GPIOA, PIN_LCD_SCK);

    /* Hardware reset (matching FUN_0800c7b4) */
    gpio_low(GPIOA, PIN_LCD_RST);
    delay_ms(50);
    gpio_high(GPIOA, PIN_LCD_RST);
    delay_ms(120);

    lcd_cmd(0x11U); /* Sleep Out */
    delay_ms(120);

    lcd_cmd(0x21U); /* Display Inversion On */

    lcd_cmd(0xB1U); lcd_data(0x05U); lcd_data(0x3AU); lcd_data(0x3AU);
    lcd_cmd(0xB2U); lcd_data(0x05U); lcd_data(0x3AU); lcd_data(0x3AU);
    lcd_cmd(0xB3U); lcd_data(0x05U); lcd_data(0x3AU); lcd_data(0x3AU);
                    lcd_data(0x05U); lcd_data(0x3AU); lcd_data(0x3AU);
    lcd_cmd(0xB4U); lcd_data(0x03U);

    lcd_cmd(0xC0U); lcd_data(0x62U); lcd_data(0x02U); lcd_data(0x04U);
    lcd_cmd(0xC1U); lcd_data(0xC0U);
    lcd_cmd(0xC2U); lcd_data(0x0DU); lcd_data(0x00U);
    lcd_cmd(0xC3U); lcd_data(0x8DU); lcd_data(0x6AU);
    lcd_cmd(0xC4U); lcd_data(0x8DU); lcd_data(0xEEU);
    lcd_cmd(0xC5U); lcd_data(0x0EU);

    st7735_set_rotation(0); /* Right-hand landscape 160x80 */

    lcd_cmd(0xE0U);
    const uint8_t gm_pos[16] = {0x10,0x0E,0x02,0x03,0x0E,0x07,0x02,0x07,0x0A,0x12,0x27,0x37,0x00,0x0D,0x0E,0x10};
    for (uint8_t i = 0; i < 16; i++) lcd_data(gm_pos[i]);

    lcd_cmd(0xE1U);
    const uint8_t gm_neg[16] = {0x10,0x0E,0x03,0x03,0x0F,0x06,0x02,0x08,0x0A,0x13,0x26,0x36,0x00,0x0D,0x0E,0x10};
    for (uint8_t i = 0; i < 16; i++) lcd_data(gm_neg[i]);

    lcd_cmd(0x3AU); lcd_data(0x05U); /* 16-bit RGB565 */
    st7735_set_rotation(0U);
    st7735_fill_rect(0, 0, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
    lcd_cmd(0x29U);                  /* Display On after GRAM is black */
    delay_ms(20);
}

void st7735_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= LCD_WIDTH || y >= LCD_HEIGHT || w == 0 || h == 0) return;
    if (x + w > LCD_WIDTH)  w = LCD_WIDTH - x;
    if (y + h > LCD_HEIGHT) h = LCD_HEIGHT - y;

    lcd_set_window(x, y, x + w - 1U, y + h - 1U);

    uint8_t hi = (uint8_t)(color >> 8);
    uint8_t lo = (uint8_t)(color & 0xFFU);
    uint32_t count = (uint32_t)w * (uint32_t)h;

    GPIOA->PBC  = (1U << PIN_LCD_CS);
    GPIOA->PBSC = (1U << PIN_LCD_DC);
    for (uint32_t i = 0; i < count; i++) {
        spi_write_byte(hi);
        spi_write_byte(lo);
    }
    GPIOA->PBSC = (1U << PIN_LCD_CS);
}

void st7735_draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (w == 0U || h == 0U) return;
    st7735_fill_rect(x, y, w, 1U, color);
    st7735_fill_rect(x, (uint16_t)(y + h - 1U), w, 1U, color);
    st7735_fill_rect(x, y, 1U, h, color);
    st7735_fill_rect((uint16_t)(x + w - 1U), y, 1U, h, color);
}

void st7735_draw_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale)
{
    if (c < 0x20 || c > 0x7E) c = '?';
    const uint8_t *glyph = font5x7[(uint8_t)(c - 0x20)];

    uint16_t w = (uint16_t)(6U * scale);
    uint16_t h = (uint16_t)(8U * scale);
    if (x + w > LCD_WIDTH || y + h > LCD_HEIGHT) return;

    lcd_set_window(x, y, x + w - 1U, y + h - 1U);

    uint8_t fg_hi = (uint8_t)(fg >> 8), fg_lo = (uint8_t)(fg & 0xFFU);
    uint8_t bg_hi = (uint8_t)(bg >> 8), bg_lo = (uint8_t)(bg & 0xFFU);

    GPIOA->PBC  = (1U << PIN_LCD_CS);
    GPIOA->PBSC = (1U << PIN_LCD_DC);
    for (uint8_t row = 0; row < 8; row++) {
        for (uint8_t sy = 0; sy < scale; sy++) {
            for (uint8_t col = 0; col < 6; col++) {
                uint8_t on = (col < 5 && row < 7) ? ((glyph[col] >> row) & 1U) : 0U;
                uint8_t hi = on ? fg_hi : bg_hi;
                uint8_t lo = on ? fg_lo : bg_lo;
                for (uint8_t sx = 0; sx < scale; sx++) {
                    spi_write_byte(hi);
                    spi_write_byte(lo);
                }
            }
        }
    }
    GPIOA->PBSC = (1U << PIN_LCD_CS);
}

void st7735_draw_string(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale)
{
    uint16_t cx = x;
    while (*s) {
        if (cx + 6U * scale > LCD_WIDTH) break;
        st7735_draw_char(cx, y, *s++, fg, bg, scale);
        cx += 6U * scale;
    }
}
