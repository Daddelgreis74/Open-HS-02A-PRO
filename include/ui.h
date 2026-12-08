#ifndef UI_H
#define UI_H

#include <stdint.h>

typedef struct {
    uint8_t  pd_idx;
    uint16_t preset[3];
    uint8_t  max_power;
    uint16_t sleep_sec;
    uint16_t sleep_temp;
    uint8_t  temp_step;
    uint8_t  brightness;
    uint8_t  buzzer_on;
    uint8_t  left_hand;
    uint8_t  unit_f;
} fw_settings_t;

#define MENU_ITEMS 13U

void ui_u32_to_str(uint32_t val, char *buf, uint8_t width);
uint16_t ui_c_to_disp(int32_t temp_c, uint8_t unit_f);

void ui_draw_splash(void);
void ui_draw_standby_frame(void);
void ui_update_standby(const fw_settings_t *cfg, uint8_t anim_step, uint16_t target_c, uint32_t vbus_mv);
void ui_draw_warning(const char *title, uint32_t vbus_mv);

void ui_draw_main_frame(void);
void ui_update_main(
    const fw_settings_t *cfg,
    const char *state_label,
    uint16_t state_color,
    uint8_t tip_err,
    int32_t temp_c,
    uint16_t target_c,
    uint8_t duty,
    uint32_t vbus_mv
);
void ui_draw_menu(const fw_settings_t *cfg, uint8_t cursor, uint8_t editing, uint8_t scroll);

#endif /* UI_H */
