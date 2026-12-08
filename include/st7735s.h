#ifndef ST7735S_H
#define ST7735S_H

#include <stdint.h>

#define LCD_WIDTH   160
#define LCD_HEIGHT  80

/* RGB565 Colors */
#define COLOR_BLACK   0x0000U
#define COLOR_WHITE   0xFFFFU
#define COLOR_RED     0xF800U
#define COLOR_GREEN   0x07E0U
#define COLOR_BLUE    0x001FU
#define COLOR_CYAN    0x07FFU
#define COLOR_YELLOW  0xFFE0U
#define COLOR_ORANGE  0xFD20U
#define COLOR_GRAY    0x4208U

/* FNIRSI HS-02A style palette */
#define COLOR_PANEL      0x4208U
#define COLOR_BORDER     0x8410U
#define COLOR_PWR_BG     0x026DU
#define COLOR_PWR_FG     0x05BFU
#define COLOR_PRESET_ACT 0xA8C6U
#define COLOR_MENU_SEL   0x035FU
#define COLOR_MENU_BDR   0x5EFFU
#define COLOR_VAL_GREEN  0x8FE0U
#define COLOR_DC_CYAN    0x76DFU

void st7735_init(void);
void st7735_set_rotation(uint8_t left_hand);
void st7735_fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void st7735_draw_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color);
void st7735_draw_char(uint16_t x, uint16_t y, char c, uint16_t fg, uint16_t bg, uint8_t scale);
void st7735_draw_string(uint16_t x, uint16_t y, const char *s, uint16_t fg, uint16_t bg, uint8_t scale);

#endif /* ST7735S_H */
