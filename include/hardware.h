#ifndef HARDWARE_H
#define HARDWARE_H

#include <stdint.h>

#define LED_MODE_OFF     0U
#define LED_MODE_STANDBY 1U
#define LED_MODE_ACTIVE  2U
#define LED_MODE_ALL     3U

void heater_init(void);
void heater_set_duty(uint8_t duty);
void heater_off(void);
void backlight_set_percent(uint8_t pct);
void backlight_fade_in(uint8_t target_pct);
void usb_pd_set_voltage(uint8_t idx);
void led_set_mode(uint8_t mode);
void buzzer_init(void);
void buzzer_beep(uint16_t ms);
void iwdg_init(void);
void iwdg_feed(void);

#endif /* HARDWARE_H */
