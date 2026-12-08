#include <stdint.h>
#include "n32g43x.h"
#include "st7735s.h"
#include "imu.h"
#include "adc.h"
#include "hardware.h"
#include "flash_cfg.h"
#include "ui.h"

/* Buttons on GPIOB (active LOW with Pull-Up) */
#define PIN_BTN_OK      3U
#define PIN_BTN_LEFT    4U
#define PIN_BTN_RIGHT   5U

typedef enum {
    STATE_STANDBY = 0,
    STATE_HEATING = 1,
    STATE_SLEEP   = 2,
    STATE_FAULT   = 3
} op_state_t;

typedef enum {
    FAULT_NONE    = 0,
    FAULT_NO_TIP  = 1,
    FAULT_LOW_V   = 2,
    FAULT_OVERTMP = 3
} fault_code_t;

typedef enum {
    SCR_STANDBY = 0,
    SCR_MAIN    = 1,
    SCR_FAULT   = 2,
    SCR_MENU    = 3
} screen_t;

static const char *fault_title_str(fault_code_t f)
{
    if (f == FAULT_LOW_V)   return "Low voltage";
    if (f == FAULT_NO_TIP)  return "NO TIP";
    if (f == FAULT_OVERTMP) return "OVERTEMP";
    return "FAULT";
}

static void beep_if_enabled(const fw_settings_t *cfg, uint16_t ms)
{
    if (cfg->buzzer_on) {
        buzzer_beep(ms);
    }
}

static void load_initial_settings(fw_settings_t *cfg)
{
    cfg->pd_idx     = 3U;   /* 20V default */
    cfg->preset[0]  = 300U;
    cfg->preset[1]  = 330U;
    cfg->preset[2]  = 360U;
    cfg->max_power  = 80U;
    cfg->sleep_sec  = 60U;
    cfg->sleep_temp = 150U;
    cfg->temp_step  = 5U;
    cfg->brightness = 100U;
    cfg->buzzer_on  = 1U;
    cfg->left_hand  = 0U;
    cfg->unit_f     = 0U;

    const uint32_t *flash_cfg = (const uint32_t *)0x0801F800U;
    if (flash_cfg[0] == 0x14U) {
        for (uint8_t i = 0; i < 3U; i++) {
            if (flash_cfg[1U + i] >= 100U && flash_cfg[1U + i] <= 450U) {
                cfg->preset[i] = (uint16_t)flash_cfg[1U + i];
            }
        }
        if (flash_cfg[9] <= 3U) {
            cfg->pd_idx = (uint8_t)flash_cfg[9];
        }
        if (flash_cfg[14] <= 1U) {
            cfg->left_hand = (uint8_t)(flash_cfg[14] == 0U ? 1U : 0U);
        }
    }

    /* Override with custom user settings stored on 0x0801F000 if present */
    (void)flash_settings_load(cfg);
}

static void adjust_menu_item(fw_settings_t *cfg, uint8_t idx, int8_t dir)
{
    static const uint16_t sleep_opts[5] = {0U, 30U, 60U, 120U, 300U};
    static const uint8_t  step_opts[3]  = {1U, 5U, 10U};

    switch (idx) {
    case 0: /* PD Volt */
        if (dir > 0 && cfg->pd_idx < 3U) cfg->pd_idx++;
        if (dir < 0 && cfg->pd_idx > 0U) cfg->pd_idx--;
        usb_pd_set_voltage(cfg->pd_idx);
        break;
    case 1: /* Preset 1..3 */
    case 2:
    case 3: {
        uint8_t p = (uint8_t)(idx - 1U);
        if (dir > 0 && cfg->preset[p] < 450U) {
            uint16_t n = (uint16_t)(cfg->preset[p] + cfg->temp_step);
            cfg->preset[p] = (n <= 450U) ? n : 450U;
        }
        if (dir < 0 && cfg->preset[p] > 100U) {
            cfg->preset[p] = (cfg->preset[p] > (100U + cfg->temp_step)) ? (uint16_t)(cfg->preset[p] - cfg->temp_step) : 100U;
        }
        break;
    }
    case 4: /* Max Power */
        if (dir > 0 && cfg->max_power < 100U) cfg->max_power += 10U;
        if (dir < 0 && cfg->max_power > 20U)  cfg->max_power -= 10U;
        break;
    case 5: /* Sleep Time */
        for (uint8_t i = 0; i < 5U; i++) {
            if (cfg->sleep_sec == sleep_opts[i]) {
                if (dir > 0 && i < 4U) cfg->sleep_sec = sleep_opts[i + 1U];
                if (dir < 0 && i > 0U) cfg->sleep_sec = sleep_opts[i - 1U];
                break;
            }
        }
        break;
    case 6: /* Sleep Temp */
        if (dir > 0 && cfg->sleep_temp < 200U) cfg->sleep_temp += 10U;
        if (dir < 0 && cfg->sleep_temp > 100U) cfg->sleep_temp -= 10U;
        break;
    case 7: /* Temp Step */
        for (uint8_t i = 0; i < 3U; i++) {
            if (cfg->temp_step == step_opts[i]) {
                if (dir > 0 && i < 2U) cfg->temp_step = step_opts[i + 1U];
                if (dir < 0 && i > 0U) cfg->temp_step = step_opts[i - 1U];
                break;
            }
        }
        break;
    case 8: /* Brightness */
        if (dir > 0 && cfg->brightness < 100U) cfg->brightness += 10U;
        if (dir < 0 && cfg->brightness > 20U)  cfg->brightness -= 10U;
        backlight_set_percent(cfg->brightness);
        break;
    case 9: /* Buzzer */
        cfg->buzzer_on ^= 1U;
        break;
    case 10: /* Hand Mode */
        cfg->left_hand ^= 1U;
        st7735_set_rotation(cfg->left_hand);
        break;
    case 11: /* Unit C/F */
        cfg->unit_f ^= 1U;
        break;
    }
}

int main(void)
{
    /* 1. Enable AFIO, GPIOA, GPIOB, GPIOD clocks */
    RCC->APB2PCLKEN |= (RCC_APB2_AFIO | RCC_APB2_IOPA | RCC_APB2_IOPB | RCC_APB2_IOPD);

    /* 2. SAFETY FIRST: Lock PA8 LOW before anything else */
    gpio_config_pin(GPIOA, 8U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_low(GPIOA, 8U);

    /* 3. Power & PD GPIO init */
    gpio_config_pin(GPIOD, 15U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_low(GPIOD, 15U);
    delay_ms(100);
    gpio_config_pin(GPIOA, 13U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_config_pin(GPIOA, 14U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_low(GPIOA, 13U);
    gpio_low(GPIOA, 14U);
    gpio_config_pin(GPIOB, 6U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);
    gpio_config_pin(GPIOB, 7U, GPIO_MODE_OUTPUT, GPIO_PUPD_NONE, 0);

    /* 4. Buttons */
    gpio_config_pin(GPIOB, PIN_BTN_OK,    GPIO_MODE_INPUT, GPIO_PUPD_UP, 0);
    gpio_config_pin(GPIOB, PIN_BTN_LEFT,  GPIO_MODE_INPUT, GPIO_PUPD_UP, 0);
    gpio_config_pin(GPIOB, PIN_BTN_RIGHT, GPIO_MODE_INPUT, GPIO_PUPD_UP, 0);

    fw_settings_t cfg;
    load_initial_settings(&cfg);
    usb_pd_set_voltage(cfg.pd_idx);

    /* 5. Initialize Display (backlight OFF), Heater PWM (0%), IMU, ADC, Buzzer, Watchdog */
    st7735_init();
    st7735_set_rotation(cfg.left_hand);
    heater_init();
    imu_type_t imu = imu_init();
    adc_init();
    buzzer_init();
    iwdg_init();

    /* 6. Draw Boot Splash with backlight OFF, then fade in cleanly */
    ui_draw_splash();
    led_set_mode(LED_MODE_ALL);
    beep_if_enabled(&cfg, 45);
    backlight_fade_in(cfg.brightness);
    for (uint8_t i = 0U; i < 10U; i++) {
        iwdg_feed();
        delay_ms(100);
    }

    op_state_t state = STATE_STANDBY;
    fault_code_t fault = FAULT_NONE;
    screen_t screen = SCR_STANDBY;
    led_set_mode(LED_MODE_STANDBY);
    ui_draw_standby_frame();

    uint8_t  preset_idx = 0U;
    uint16_t target_c = cfg.preset[0];
    uint8_t duty = 0U;

    float temp_smooth = 25.0f;
    float prev_temp_pid = 25.0f;
    float pid_i = 0.0f;
    int16_t prev_x = 0, prev_y = 0, prev_z = 0;
    uint32_t idle_ticks = 0U;
    uint8_t low_v_cnt = 0U;
    uint8_t ready_beeped = 0U;
    uint8_t anim_div = 0U;
    uint8_t anim_step = 0U;

    /* Button & menu state */
    uint8_t in_menu = 0U, menu_cursor = 0U, menu_edit = 0U, menu_scroll = 0U, menu_dirty = 0U, cfg_changed = 0U;
    uint8_t ok_ticks = 0U, ok_long_handled = 0U;
    uint8_t plus_ticks = 0U, plus_long_handled = 0U, both_handled = 0U;
    uint8_t prev_minus = 0U, prev_plus = 0U;

    while (1) {
        iwdg_feed();

        /* Always turn heater OFF and wait 2ms for op-amp settling before tip ADC */
        heater_off();
        delay_ms(2);

        uint32_t tip_sum = 0U;
        for (uint8_t i = 0; i < 4U; i++) {
            tip_sum += adc_read_channel(ADC_CH_TIP);
        }
        uint16_t tip_raw = (uint16_t)(tip_sum >> 2);
        uint32_t vbus_mv = adc_read_vbus_mv();

        float temp_inst = adc_raw_to_temp_c(tip_raw);
        temp_smooth = temp_smooth * 0.75f + temp_inst * 0.25f;

        /* IMU motion detection (~20 Hz) */
        int16_t ix = 0, iy = 0, iz = 0;
        uint8_t moved = 0U;
        if (imu_read_xyz(imu, &ix, &iy, &iz)) {
            int32_t dx = ix - prev_x; if (dx < 0) dx = -dx;
            int32_t dy = iy - prev_y; if (dy < 0) dy = -dy;
            int32_t dz = iz - prev_z; if (dz < 0) dz = -dz;
            if ((dx + dy + dz) > 60) {
                moved = 1U;
            }
            prev_x = ix; prev_y = iy; prev_z = iz;
        }

        if (moved) {
            idle_ticks = 0U;
            if (state == STATE_SLEEP) {
                state = STATE_HEATING;
                ready_beeped = 0U;
                prev_temp_pid = temp_smooth;
                led_set_mode(LED_MODE_ACTIVE);
                beep_if_enabled(&cfg, 20);
            }
        } else if (state == STATE_HEATING && cfg.sleep_sec > 0U) {
            idle_ticks++;
            if (idle_ticks >= ((uint32_t)cfg.sleep_sec * 20U)) {
                state = STATE_SLEEP;
                beep_if_enabled(&cfg, 40);
            }
        }

        /* Read buttons (swap -/+ automatically in left-hand mode) */
        uint8_t btn_ok    = (uint8_t)!gpio_read(GPIOB, PIN_BTN_OK);
        uint8_t btn_left  = (uint8_t)!gpio_read(GPIOB, PIN_BTN_LEFT);
        uint8_t btn_right = (uint8_t)!gpio_read(GPIOB, PIN_BTN_RIGHT);
        uint8_t btn_minus = cfg.left_hand ? btn_right : btn_left;
        uint8_t btn_plus  = cfg.left_hand ? btn_left  : btn_right;

        uint8_t ok_short = 0U, ok_long = 0U;
        if (btn_ok) {
            if (ok_ticks < 200U) ok_ticks++;
            if (ok_ticks == 14U && !ok_long_handled) { /* ~700 ms */
                ok_long = 1U;
                ok_long_handled = 1U;
            }
        } else {
            if (ok_ticks > 0U && !ok_long_handled) {
                ok_short = 1U;
            }
            ok_ticks = 0U;
            ok_long_handled = 0U;
        }
        uint8_t minus_edge = (btn_minus && !prev_minus);
        uint8_t plus_edge  = (btn_plus  && !prev_plus);
        prev_minus = btn_minus;
        prev_plus  = btn_plus;

        /* Menu toggle on long OK */
        if (ok_long) {
            in_menu ^= 1U;
            menu_edit = 0U;
            if (in_menu) {
                heater_off();
                duty = 0U;
                screen = SCR_MENU;
                menu_dirty = 1U;
                st7735_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
                beep_if_enabled(&cfg, 35);
            } else {
                if (cfg_changed) {
                    (void)flash_settings_save(&cfg);
                    cfg_changed = 0U;
                    beep_if_enabled(&cfg, 20);
                    delay_ms(30);
                    beep_if_enabled(&cfg, 35);
                } else {
                    beep_if_enabled(&cfg, 35);
                }
                if (state == STATE_STANDBY) {
                    led_set_mode(LED_MODE_STANDBY);
                    ui_draw_standby_frame();
                    screen = SCR_STANDBY;
                } else if (state == STATE_FAULT) {
                    led_set_mode(LED_MODE_OFF);
                    ui_draw_warning(fault_title_str(fault), vbus_mv);
                    screen = SCR_FAULT;
                } else {
                    led_set_mode(LED_MODE_ACTIVE);
                    ui_draw_main_frame();
                    screen = SCR_MAIN;
                }
            }
        }

        if (in_menu) {
            heater_off();
            duty = 0U;

            if (ok_short) {
                if (menu_cursor == (MENU_ITEMS - 1U)) {
                    in_menu = 0U;
                    if (cfg_changed) {
                        (void)flash_settings_save(&cfg);
                        cfg_changed = 0U;
                        beep_if_enabled(&cfg, 20);
                        delay_ms(30);
                        beep_if_enabled(&cfg, 35);
                    } else {
                        beep_if_enabled(&cfg, 25);
                    }
                    if (state == STATE_STANDBY) {
                        led_set_mode(LED_MODE_STANDBY);
                        ui_draw_standby_frame();
                        screen = SCR_STANDBY;
                    } else if (state == STATE_FAULT) {
                        led_set_mode(LED_MODE_OFF);
                        ui_draw_warning(fault_title_str(fault), vbus_mv);
                        screen = SCR_FAULT;
                    } else {
                        led_set_mode(LED_MODE_ACTIVE);
                        ui_draw_main_frame();
                        screen = SCR_MAIN;
                    }
                } else {
                    if (menu_cursor >= 9U) {
                        adjust_menu_item(&cfg, menu_cursor, 1);
                        cfg_changed = 1U;
                    } else {
                        menu_edit ^= 1U;
                    }
                    menu_dirty = 1U;
                    beep_if_enabled(&cfg, 15);
                }
            }
            if (in_menu && (minus_edge || plus_edge)) {
                int8_t dir = plus_edge ? 1 : -1;
                if (menu_edit) {
                    adjust_menu_item(&cfg, menu_cursor, dir);
                    cfg_changed = 1U;
                } else {
                    if (dir > 0 && menu_cursor < (MENU_ITEMS - 1U)) menu_cursor++;
                    if (dir < 0 && menu_cursor > 0U)                menu_cursor--;
                    if (menu_cursor < menu_scroll)       menu_scroll = menu_cursor;
                    if (menu_cursor >= menu_scroll + 3U) menu_scroll = (uint8_t)(menu_cursor - 2U);
                }
                menu_dirty = 1U;
                beep_if_enabled(&cfg, 12);
            }
            if (in_menu && menu_dirty) {
                ui_draw_menu(&cfg, menu_cursor, menu_edit, menu_scroll);
                menu_dirty = 0U;
            }
            delay_ms(48);
            continue;
        }

        /* Quick preset switch: (-) + (+) together OR hold (+) ~500 ms */
        uint8_t preset_cycle = 0U;
        if (btn_minus && btn_plus) {
            if (!both_handled) {
                preset_cycle = 1U;
                both_handled = 1U;
            }
            plus_ticks = 0U;
        } else {
            both_handled = 0U;
            if (btn_plus && !btn_minus) {
                if (plus_ticks < 200U) plus_ticks++;
                if (plus_ticks == 10U && !plus_long_handled) {
                    preset_cycle = 1U;
                    plus_long_handled = 1U;
                }
            } else {
                plus_ticks = 0U;
                plus_long_handled = 0U;
            }
        }
        if (preset_cycle) {
            preset_idx = (uint8_t)((preset_idx + 1U) % 3U);
            target_c = cfg.preset[preset_idx];
            ready_beeped = 0U;
            beep_if_enabled(&cfg, 25);
        }

        /* Main screen button handling */
        if (ok_short) {
            beep_if_enabled(&cfg, 25);
            if (state == STATE_FAULT) {
                fault = FAULT_NONE;
                state = STATE_STANDBY;
                pid_i = 0.0f;
                led_set_mode(LED_MODE_STANDBY);
                ui_draw_standby_frame();
                screen = SCR_STANDBY;
            } else if (state == STATE_STANDBY) {
                state = STATE_HEATING;
                idle_ticks = 0U;
                low_v_cnt = 0U;
                pid_i = 0.0f;
                prev_temp_pid = temp_smooth;
                ready_beeped = 0U;
                led_set_mode(LED_MODE_ACTIVE);
                if (screen != SCR_MAIN) {
                    ui_draw_main_frame();
                    screen = SCR_MAIN;
                }
            } else if (state == STATE_SLEEP) {
                state = STATE_HEATING;
                idle_ticks = 0U;
                prev_temp_pid = temp_smooth;
                ready_beeped = 0U;
                led_set_mode(LED_MODE_ACTIVE);
            } else {
                state = STATE_STANDBY;
                heater_off();
                duty = 0U;
                led_set_mode(LED_MODE_STANDBY);
                ui_draw_standby_frame();
                screen = SCR_STANDBY;
            }
        }
        if (minus_edge && !btn_plus && target_c > 100U) {
            uint16_t next = (target_c > (100U + cfg.temp_step)) ? (uint16_t)(target_c - cfg.temp_step) : 100U;
            target_c = next;
            ready_beeped = 0U;
            beep_if_enabled(&cfg, 12);
        }
        if (plus_edge && !btn_minus && target_c < 450U) {
            uint16_t next = (target_c + cfg.temp_step < 450U) ? (uint16_t)(target_c + cfg.temp_step) : 450U;
            target_c = next;
            ready_beeped = 0U;
            beep_if_enabled(&cfg, 12);
        }

        /* Safety checks */
        if (tip_raw >= 4000U) {
            if (state == STATE_HEATING || state == STATE_SLEEP) {
                state = STATE_FAULT;
                fault = FAULT_NO_TIP;
            }
        } else if (temp_smooth > 465.0f) {
            state = STATE_FAULT;
            fault = FAULT_OVERTMP;
        }

        if ((state == STATE_HEATING || state == STATE_SLEEP) && vbus_mv < 6000U) {
            if (++low_v_cnt >= 5U) {
                state = STATE_FAULT;
                fault = FAULT_LOW_V;
            }
        } else {
            low_v_cnt = 0U;
        }

        if (state == STATE_FAULT) {
            heater_off();
            duty = 0U;
            led_set_mode(LED_MODE_OFF);
            if (screen != SCR_FAULT) {
                ui_draw_warning(fault_title_str(fault), vbus_mv);
                screen = SCR_FAULT;
                beep_if_enabled(&cfg, 70);
                delay_ms(60);
                beep_if_enabled(&cfg, 70);
            }
        }

        /* Tuned PID Heater Control with derivative-on-measurement & anti-windup */
        if ((state == STATE_HEATING || state == STATE_SLEEP) && tip_raw < 4000U) {
            float sp = (state == STATE_SLEEP) ? (float)cfg.sleep_temp : (float)target_c;
            float err = sp - temp_smooth;
            float d_temp = temp_smooth - prev_temp_pid;
            prev_temp_pid = temp_smooth;

            uint8_t volt_cap = cfg.max_power;
            if (vbus_mv > 17000U && volt_cap > 55U)      volt_cap = 55U;
            else if (vbus_mv > 14000U && volt_cap > 65U) volt_cap = 65U;
            else if (vbus_mv > 10500U && volt_cap > 80U) volt_cap = 80U;

            if (err > 25.0f) {
                pid_i = 0.0f;
                duty = volt_cap;
            } else {
                pid_i += err * 0.04f;
                if (pid_i > (float)volt_cap) pid_i = (float)volt_cap;
                if (pid_i < 0.0f)            pid_i = 0.0f;
                float out = err * 2.0f + pid_i - d_temp * 1.8f;
                if (out < 0.0f)             out = 0.0f;
                if (out > (float)volt_cap)  out = (float)volt_cap;
                duty = (uint8_t)out;
            }
            heater_set_duty(duty);
        } else {
            duty = 0U;
            heater_off();
            prev_temp_pid = temp_smooth;
        }

        /* Status label, Ready-Beep & flicker-free screen update */
        uint16_t st_col = COLOR_GRAY;
        const char *st_txt = "STANDBY";
        if (state == STATE_HEATING) {
            int32_t diff = (int32_t)target_c - (int32_t)(temp_smooth + 0.5f);
            if (diff >= -3 && diff <= 3) {
                st_col = COLOR_GREEN; st_txt = "READY  ";
                if (tip_raw < 4000U && !ready_beeped) {
                    ready_beeped = 1U;
                    beep_if_enabled(&cfg, 35);
                    delay_ms(45);
                    beep_if_enabled(&cfg, 65);
                }
            } else {
                st_col = COLOR_YELLOW; st_txt = "HEATING";
            }
        } else if (state == STATE_SLEEP) {
            st_col = COLOR_CYAN; st_txt = "SLEEP  ";
        } else if (state == STATE_FAULT) {
            st_col = COLOR_RED;
            st_txt = (fault == FAULT_NO_TIP)  ? "NO TIP " :
                     (fault == FAULT_LOW_V)   ? "LOW V  " : "OVRTMP ";
        }

        if (screen == SCR_STANDBY) {
            if (++anim_div >= 4U) {
                anim_div = 0U;
                anim_step++;
            }
            ui_update_standby(&cfg, anim_step, target_c, vbus_mv);
        } else if (screen == SCR_MAIN) {
            ui_update_main(
                &cfg,
                st_txt,
                st_col,
                (uint8_t)(tip_raw >= 4000U),
                (int32_t)(temp_smooth + 0.5f),
                (state == STATE_SLEEP) ? cfg.sleep_temp : target_c,
                duty,
                vbus_mv
            );
        }

        delay_ms(48);
    }
}
