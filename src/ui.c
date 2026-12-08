#include "ui.h"
#include "st7735s.h"

typedef struct {
    uint16_t panel;
    uint16_t border;
    uint16_t pwr_bg;
    uint16_t pwr_fg;
    uint16_t preset_act;
    uint16_t menu_sel;
    uint16_t menu_bdr;
    uint16_t val_green;
    uint16_t accent;
} ui_theme_t;

static const ui_theme_t s_themes[3] = {
    /* 0: Classic */
    { COLOR_PANEL, COLOR_BORDER, COLOR_PWR_BG, COLOR_PWR_FG, COLOR_PRESET_ACT, COLOR_MENU_SEL, COLOR_MENU_BDR, COLOR_VAL_GREEN, COLOR_DC_CYAN },
    /* 1: Nordic Ice */
    { 0x1947U, 0x3C99U, 0x098AU, 0x36FFU, 0x03B7U, 0x02F7U, 0x7F7FU, 0x5FFCU, 0x7FFFU },
    /* 2: Cyber Amber */
    { 0x3142U, 0xCA40U, 0x30C0U, 0xFC80U, 0xA280U, 0x8200U, 0xFE40U, 0xFFE6U, 0xFD60U }
};

static const ui_theme_t *ui_get_theme(const fw_settings_t *cfg)
{
    uint8_t idx = (cfg != 0 && cfg->theme < 3U) ? cfg->theme : 0U;
    return &s_themes[idx];
}

void ui_u32_to_str(uint32_t val, char *buf, uint8_t width)
{
    char tmp[12];
    uint8_t idx = 0U;

    if (val == 0U) {
        tmp[idx++] = '0';
    } else {
        while (val > 0U && idx < sizeof(tmp)) {
            tmp[idx++] = (char)('0' + (val % 10U));
            val /= 10U;
        }
    }
    while (idx < width && idx < sizeof(tmp)) {
        tmp[idx++] = ' ';
    }
    while (idx > 0U) {
        *buf++ = tmp[--idx];
    }
    *buf = '\0';
}

uint16_t ui_c_to_disp(int32_t temp_c, uint8_t unit_f)
{
    if (!unit_f) return (uint16_t)(temp_c < 0 ? 0 : temp_c);
    int32_t f = (temp_c * 9) / 5 + 32;
    return (uint16_t)(f < 0 ? 0 : f);
}

/* 7-segment bitmasks: a=0x01, b=0x02, c=0x04, d=0x08, e=0x10, f=0x20, g=0x40 */
static uint8_t seg_mask_for_char(char ch)
{
    switch (ch) {
    case '0': return 0x3FU;
    case '1': return 0x06U;
    case '2': return 0x5BU;
    case '3': return 0x4FU;
    case '4': return 0x66U;
    case '5': return 0x6DU;
    case '6': return 0x7DU;
    case '7': return 0x07U;
    case '8': return 0x7FU;
    case '9': return 0x6FU;
    case '-': return 0x40U;
    case 'E': return 0x79U;
    case 'r': return 0x50U;
    default:  return 0x00U; /* blank */
    }
}

/* Crisp 22x34 beveled 7-segment digit (no full-box clear to eliminate flicker) */
static void draw_7seg_digit(uint16_t x, uint16_t y, char ch, uint16_t fg, uint16_t bg)
{
    uint8_t mask = seg_mask_for_char(ch);
    uint16_t c_a = (mask & 0x01U) ? fg : bg;
    uint16_t c_b = (mask & 0x02U) ? fg : bg;
    uint16_t c_c = (mask & 0x04U) ? fg : bg;
    uint16_t c_d = (mask & 0x08U) ? fg : bg;
    uint16_t c_e = (mask & 0x10U) ? fg : bg;
    uint16_t c_f = (mask & 0x20U) ? fg : bg;
    uint16_t c_g = (mask & 0x40U) ? fg : bg;

    /* Horizontal segments (a, g, d) - 4 px thick */
    st7735_fill_rect((uint16_t)(x + 4U), (uint16_t)(y + 0U),  14U, 4U, c_a);
    st7735_fill_rect((uint16_t)(x + 4U), (uint16_t)(y + 15U), 14U, 4U, c_g);
    st7735_fill_rect((uint16_t)(x + 4U), (uint16_t)(y + 30U), 14U, 4U, c_d);

    /* Upper vertical segments (f, b) */
    st7735_fill_rect((uint16_t)(x + 0U),  (uint16_t)(y + 3U), 4U, 12U, c_f);
    st7735_fill_rect((uint16_t)(x + 18U), (uint16_t)(y + 3U), 4U, 12U, c_b);

    /* Lower vertical segments (e, c) */
    st7735_fill_rect((uint16_t)(x + 0U),  (uint16_t)(y + 19U), 4U, 12U, c_e);
    st7735_fill_rect((uint16_t)(x + 18U), (uint16_t)(y + 19U), 4U, 12U, c_c);
}

static void draw_deg_unit(uint16_t x, uint16_t y, char unit, uint16_t fg, uint16_t bg)
{
    /* 3x3 hollow degree circle */
    st7735_fill_rect(x, y, 3U, 3U, bg);
    st7735_draw_rect(x, y, 3U, 3U, fg);
    st7735_draw_char((uint16_t)(x + 4U), (uint16_t)(y + 1U), unit, fg, bg, 2U);
}

static void format_vbus_compact(uint32_t mv, char *buf)
{
    uint32_t tenths = (mv + 50U) / 100U;
    uint32_t volts  = tenths / 10U;
    uint32_t dec    = tenths % 10U;
    buf[0] = (volts >= 10U) ? (char)('0' + (volts / 10U)) : ' ';
    buf[1] = (char)('0' + (volts % 10U));
    buf[2] = '.';
    buf[3] = (char)('0' + dec);
    buf[4] = 'V';
    buf[5] = '\0';
}

typedef struct {
    uint8_t  valid;
    const char *state_label;
    uint16_t state_color;
    uint8_t  boost_sec;
    uint16_t watts;
    uint8_t  tip_err;
    char     digit_ch[3];
    uint16_t digit_col;
    uint8_t  unit_f;
    uint16_t pw;
    uint16_t disp_set;
    uint8_t  preset_mask;
    uint32_t vbus_tenths;
} main_cache_t;

typedef struct {
    uint8_t  valid;
    uint8_t  anim_step;
    uint16_t disp_set;
    uint8_t  unit_f;
    uint32_t vbus_tenths;
} standby_cache_t;

static main_cache_t    s_main_cache;
static standby_cache_t s_stby_cache;

void ui_draw_splash(const fw_settings_t *cfg)
{
    const ui_theme_t *th = ui_get_theme(cfg);
    st7735_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
    st7735_fill_rect(10U, 12U, 140U, 2U, th->menu_sel);
    st7735_fill_rect(10U, 64U, 140U, 2U, th->menu_sel);
    st7735_draw_string(14U, 22U, "Open-HS-02A", th->accent, COLOR_BLACK, 2U);
    st7735_draw_string(47U, 46U, "PRO EDITION", COLOR_WHITE, COLOR_BLACK, 1U);
    st7735_draw_string(128U, 70U, "v1.1", COLOR_GRAY, COLOR_BLACK, 1U);
}

void ui_draw_standby_frame(const fw_settings_t *cfg)
{
    const ui_theme_t *th = ui_get_theme(cfg);
    s_stby_cache.valid = 0U;
    st7735_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
    st7735_draw_string(4U, 3U, "Open-HS-02A", COLOR_GRAY, COLOR_BLACK, 1U);
    st7735_draw_string(86U, 3U, "Hold OK:Menu", COLOR_GRAY, COLOR_BLACK, 1U);

    /* Centered themed [OK] box */
    st7735_fill_rect(56U, 22U, 48U, 28U, th->menu_sel);
    st7735_draw_rect(56U, 22U, 48U, 28U, th->menu_bdr);
    st7735_draw_rect(57U, 23U, 46U, 26U, th->menu_bdr);
    st7735_draw_string(69U, 29U, "OK", COLOR_WHITE, th->menu_sel, 2U);

    st7735_fill_rect(0U, 62U, LCD_WIDTH, 1U, th->panel);
}

static void draw_arrow_right(uint16_t x, uint16_t y, uint16_t color)
{
    st7735_fill_rect(x, (uint16_t)(y + 4U), 10U, 4U, color);
    st7735_fill_rect((uint16_t)(x + 10U), (uint16_t)(y + 1U), 2U, 10U, color);
    st7735_fill_rect((uint16_t)(x + 12U), (uint16_t)(y + 2U), 2U, 8U, color);
    st7735_fill_rect((uint16_t)(x + 14U), (uint16_t)(y + 4U), 2U, 4U, color);
    st7735_fill_rect((uint16_t)(x + 16U), (uint16_t)(y + 5U), 1U, 2U, color);
}

static void draw_arrow_left(uint16_t x_tip, uint16_t y, uint16_t color)
{
    st7735_fill_rect(x_tip, (uint16_t)(y + 5U), 1U, 2U, color);
    st7735_fill_rect((uint16_t)(x_tip + 1U), (uint16_t)(y + 4U), 2U, 4U, color);
    st7735_fill_rect((uint16_t)(x_tip + 3U), (uint16_t)(y + 2U), 2U, 8U, color);
    st7735_fill_rect((uint16_t)(x_tip + 5U), (uint16_t)(y + 1U), 2U, 10U, color);
    st7735_fill_rect((uint16_t)(x_tip + 7U), (uint16_t)(y + 4U), 10U, 4U, color);
}

void ui_update_standby(const fw_settings_t *cfg, uint8_t anim_step, uint16_t target_c, uint32_t vbus_mv)
{
    const ui_theme_t *th = ui_get_theme(cfg);
    uint8_t step = (uint8_t)(anim_step & 3U);
    if (!s_stby_cache.valid || s_stby_cache.anim_step != step) {
        uint16_t off = (uint16_t)(step * 4U);
        st7735_fill_rect(14U, 26U, 38U, 20U, COLOR_BLACK);
        st7735_fill_rect(108U, 26U, 38U, 20U, COLOR_BLACK);
        draw_arrow_right((uint16_t)(20U + off), 30U, th->accent);
        draw_arrow_left((uint16_t)(123U - off), 30U, th->accent);
        s_stby_cache.anim_step = step;
    }

    uint16_t disp_set = ui_c_to_disp(target_c, cfg->unit_f);
    if (!s_stby_cache.valid || s_stby_cache.disp_set != disp_set || s_stby_cache.unit_f != cfg->unit_f) {
        char buf[8];
        ui_u32_to_str(disp_set, buf, 3U);
        buf[3] = cfg->unit_f ? 'F' : 'C';
        buf[4] = '\0';
        st7735_draw_string(4U, 67U, "Set:", COLOR_GRAY, COLOR_BLACK, 1U);
        st7735_draw_string(28U, 67U, buf, COLOR_WHITE, COLOR_BLACK, 1U);
        s_stby_cache.disp_set = disp_set;
        s_stby_cache.unit_f = cfg->unit_f;
    }

    uint32_t vbus_tenths = (vbus_mv + 50U) / 100U;
    if (!s_stby_cache.valid || s_stby_cache.vbus_tenths != vbus_tenths) {
        char vbuf[8];
        format_vbus_compact(vbus_mv, vbuf);
        st7735_draw_string(106U, 67U, "DC:", COLOR_GRAY, COLOR_BLACK, 1U);
        st7735_draw_string(124U, 67U, vbuf, th->accent, COLOR_BLACK, 1U);
        s_stby_cache.vbus_tenths = vbus_tenths;
    }

    s_stby_cache.valid = 1U;
}

void ui_draw_warning(const char *title, uint32_t vbus_mv)
{
    st7735_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);

    /* Centered red warning triangle (y=6..40) */
    for (uint16_t row = 0U; row <= 34U; row++) {
        uint16_t half_w = (uint16_t)((row * 22U) / 34U);
        st7735_fill_rect((uint16_t)(80U - half_w), (uint16_t)(6U + row), (uint16_t)(half_w * 2U + 1U), 1U, COLOR_RED);
    }
    /* Bold white exclamation mark inside triangle */
    st7735_fill_rect(78U, 15U, 4U, 14U, COLOR_WHITE);
    st7735_fill_rect(78U, 32U, 4U, 4U, COLOR_WHITE);

    /* Centered title */
    uint16_t len = 0U;
    while (title[len] != '\0') {
        len++;
    }
    uint16_t tx = (len * 6U < LCD_WIDTH) ? (uint16_t)((LCD_WIDTH - len * 6U) / 2U) : 0U;
    st7735_draw_string(tx, 48U, title, COLOR_WHITE, COLOR_BLACK, 1U);

    /* Bottom line */
    char vbuf[8];
    format_vbus_compact(vbus_mv, vbuf);
    st7735_draw_string(4U, 66U, "DC:", COLOR_GRAY, COLOR_BLACK, 1U);
    st7735_draw_string(22U, 66U, vbuf, COLOR_DC_CYAN, COLOR_BLACK, 1U);
    st7735_draw_string(108U, 66U, "OK:Reset", COLOR_GRAY, COLOR_BLACK, 1U);
}

void ui_draw_main_frame(const fw_settings_t *cfg)
{
    const ui_theme_t *th = ui_get_theme(cfg);
    s_main_cache.valid = 0U;

    /* Left top: Live temperature area */
    st7735_fill_rect(0U, 0U, 100U, 60U, COLOR_BLACK);
    st7735_draw_rect(0U, 0U, 100U, 60U, th->border);

    /* Left bottom: Power bar track */
    st7735_fill_rect(0U, 60U, 100U, 20U, th->pwr_bg);
    st7735_draw_rect(0U, 60U, 100U, 20U, th->border);

    /* Right top: Set TEMP */
    st7735_fill_rect(100U, 0U, 60U, 40U, th->panel);
    st7735_draw_rect(100U, 0U, 60U, 40U, th->border);
    st7735_draw_string(103U, 4U, "Set TEMP:", COLOR_WHITE, th->panel, 1U);

    /* Right middle: Preset boxes [1][2][3] */
    st7735_fill_rect(100U, 40U, 60U, 20U, th->panel);
    st7735_draw_rect(100U, 40U, 60U, 20U, th->border);

    /* Right bottom: DC voltage */
    st7735_fill_rect(100U, 60U, 60U, 20U, th->panel);
    st7735_draw_rect(100U, 60U, 60U, 20U, th->border);
    st7735_draw_string(103U, 66U, "DC:", COLOR_WHITE, th->panel, 1U);
}

void ui_update_main(
    const fw_settings_t *cfg,
    const char *state_label,
    uint16_t state_color,
    uint8_t tip_err,
    int32_t temp_c,
    uint16_t target_c,
    uint8_t duty,
    uint32_t vbus_mv,
    uint16_t watts,
    uint8_t boost_sec
)
{
    const ui_theme_t *th = ui_get_theme(cfg);

    /* 1. Status badge (or Boost countdown) top-left inside black frame */
    if (!s_main_cache.valid || s_main_cache.state_label != state_label ||
        s_main_cache.state_color != state_color || s_main_cache.boost_sec != boost_sec) {
        if (boost_sec > 0U) {
            char bbuf[8] = "BST  0s";
            bbuf[4] = (boost_sec >= 10U) ? (char)('0' + (boost_sec / 10U)) : ' ';
            bbuf[5] = (char)('0' + (boost_sec % 10U));
            st7735_draw_string(4U, 4U, bbuf, COLOR_ORANGE, COLOR_BLACK, 1U);
        } else {
            st7735_draw_string(4U, 4U, state_label, state_color, COLOR_BLACK, 1U);
        }
        s_main_cache.state_label = state_label;
        s_main_cache.state_color = state_color;
        s_main_cache.boost_sec   = boost_sec;
    }

    /* 1b. Real-time power in Watts top-right of black frame (x=72, y=4) */
    if (!s_main_cache.valid || s_main_cache.watts != watts) {
        char wbuf[6];
        ui_u32_to_str(watts > 999U ? 999U : watts, wbuf, 3U);
        wbuf[3] = 'W';
        wbuf[4] = '\0';
        st7735_draw_string(72U, 4U, wbuf, th->accent, COLOR_BLACK, 1U);
        s_main_cache.watts = watts;
    }

    /* 2. Giant 7-segment live temperature (x=6, 31, 56; y=17) */
    char tbuf[8];
    uint16_t dcol;
    if (tip_err) {
        tbuf[0] = 'E'; tbuf[1] = 'r'; tbuf[2] = 'r';
        dcol = COLOR_RED;
    } else {
        uint16_t disp_t = ui_c_to_disp(temp_c, cfg->unit_f);
        ui_u32_to_str(disp_t, tbuf, 3U);
        dcol = COLOR_WHITE;
        if (boost_sec > 0U)                   dcol = COLOR_ORANGE;
        else if (state_color == COLOR_GREEN)  dcol = COLOR_GREEN;
        else if (state_color == COLOR_YELLOW) dcol = COLOR_YELLOW;
    }

    for (uint8_t i = 0U; i < 3U; i++) {
        if (!s_main_cache.valid || s_main_cache.digit_ch[i] != tbuf[i] || s_main_cache.digit_col != dcol) {
            draw_7seg_digit((uint16_t)(6U + i * 25U), 17U, tbuf[i], dcol, COLOR_BLACK);
            s_main_cache.digit_ch[i] = tbuf[i];
        }
    }
    s_main_cache.digit_col = dcol;

    if (!s_main_cache.valid || s_main_cache.tip_err != tip_err || s_main_cache.unit_f != cfg->unit_f) {
        if (tip_err) {
            st7735_fill_rect(81U, 34U, 16U, 18U, COLOR_BLACK);
        } else {
            draw_deg_unit(81U, 34U, cfg->unit_f ? 'F' : 'C', COLOR_WHITE, COLOR_BLACK);
        }
        s_main_cache.tip_err = tip_err;
    }

    /* 3. Power bar bottom-left (inside 2,62,96,16) */
    uint16_t pw = (uint16_t)((duty * 96U) / 100U);
    if (!s_main_cache.valid || s_main_cache.pw != pw) {
        if (pw > 0U) {
            st7735_fill_rect(2U, 62U, pw, 16U, th->pwr_fg);
        }
        if (pw < 96U) {
            st7735_fill_rect((uint16_t)(2U + pw), 62U, (uint16_t)(96U - pw), 16U, th->pwr_bg);
        }
        s_main_cache.pw = pw;
    }

    /* 4. Set TEMP right-top */
    uint16_t disp_set = ui_c_to_disp(target_c, cfg->unit_f);
    if (!s_main_cache.valid || s_main_cache.disp_set != disp_set || s_main_cache.unit_f != cfg->unit_f) {
        ui_u32_to_str(disp_set, tbuf, 3U);
        st7735_draw_string(105U, 18U, tbuf, COLOR_WHITE, th->panel, 2U);
        st7735_draw_char(145U, 24U, cfg->unit_f ? 'F' : 'C', COLOR_WHITE, th->panel, 1U);
        s_main_cache.disp_set = disp_set;
    }
    s_main_cache.unit_f = cfg->unit_f;

    /* 5. Three framed preset boxes [1] [2] [3] */
    uint8_t preset_mask = 0U;
    for (uint8_t i = 0U; i < 3U; i++) {
        if (target_c == cfg->preset[i]) {
            preset_mask |= (uint8_t)(1U << i);
        }
    }
    if (!s_main_cache.valid || s_main_cache.preset_mask != preset_mask) {
        for (uint8_t i = 0U; i < 3U; i++) {
            uint16_t bx = (uint16_t)(103U + i * 19U);
            uint8_t act = (uint8_t)((preset_mask >> i) & 1U);
            uint16_t fill = act ? th->preset_act : th->panel;
            char num[2] = { (char)('1' + i), '\0' };
            st7735_fill_rect(bx, 42U, 17U, 16U, fill);
            st7735_draw_rect(bx, 42U, 17U, 16U, th->border);
            st7735_draw_string((uint16_t)(bx + 6U), 46U, num, COLOR_WHITE, fill, 1U);
        }
        s_main_cache.preset_mask = preset_mask;
    }

    /* 6. Live DC voltage right-bottom */
    uint32_t vbus_tenths = (vbus_mv + 50U) / 100U;
    if (!s_main_cache.valid || s_main_cache.vbus_tenths != vbus_tenths) {
        char vbuf[8];
        format_vbus_compact(vbus_mv, vbuf);
        st7735_draw_string(124U, 66U, vbuf, th->accent, th->panel, 1U);
        s_main_cache.vbus_tenths = vbus_tenths;
    }

    s_main_cache.valid = 1U;
}

void ui_draw_graph_frame(const fw_settings_t *cfg)
{
    const ui_theme_t *th = ui_get_theme(cfg);
    st7735_fill_rect(0U, 0U, LCD_WIDTH, LCD_HEIGHT, COLOR_BLACK);
    st7735_fill_rect(0U, 0U, LCD_WIDTH, 15U, th->panel);
    st7735_draw_rect(0U, 16U, LCD_WIDTH, 64U, th->border);
}

void ui_update_graph(
    const fw_settings_t *cfg,
    const uint16_t *temp_hist,
    const uint8_t *duty_hist,
    uint8_t hist_head,
    int32_t temp_c,
    uint16_t target_c,
    uint16_t watts,
    uint32_t vbus_mv,
    uint8_t boost_sec
)
{
    const ui_theme_t *th = ui_get_theme(cfg);

    /* Top summary strip (y=4) */
    char tbuf[8];
    ui_u32_to_str(ui_c_to_disp(temp_c, cfg->unit_f), tbuf, 3U);
    tbuf[3] = cfg->unit_f ? 'F' : 'C';
    tbuf[4] = '\0';
    st7735_draw_string(3U, 4U, tbuf, COLOR_WHITE, th->panel, 1U);

    char sbuf[8];
    sbuf[0] = boost_sec > 0U ? 'B' : 'S';
    sbuf[1] = ':';
    ui_u32_to_str(ui_c_to_disp(target_c, cfg->unit_f), &sbuf[2], 3U);
    st7735_draw_string(34U, 4U, sbuf, boost_sec > 0U ? COLOR_ORANGE : COLOR_VAL_GREEN, th->panel, 1U);

    char wbuf[6];
    ui_u32_to_str(watts > 999U ? 999U : watts, wbuf, 3U);
    wbuf[3] = 'W';
    wbuf[4] = '\0';
    st7735_draw_string(74U, 4U, wbuf, th->accent, th->panel, 1U);

    char vbuf[8];
    format_vbus_compact(vbus_mv, vbuf);
    st7735_draw_string(124U, 4U, vbuf, th->accent, th->panel, 1U);

    /* Target setpoint dashed line Y (0..450 C -> y=76..18) */
    uint16_t sp_clamped = (target_c > 450U) ? 450U : target_c;
    uint16_t y_sp = (uint16_t)(76U - ((uint32_t)sp_clamped * 58U) / 450U);

    /* Plot 78 samples (2 px wide each = 156 px inside x=2..157, y=18..77) */
    for (uint8_t i = 0U; i < GRAPH_SAMPLES; i++) {
        uint8_t idx = (uint8_t)((hist_head + i) % GRAPH_SAMPLES);
        uint16_t x = (uint16_t)(2U + i * 2U);

        st7735_fill_rect(x, 18U, 2U, 60U, COLOR_BLACK);

        uint8_t d = duty_hist[idx];
        if (d > 100U) d = 100U;
        uint16_t ph = (uint16_t)(((uint32_t)d * 26U) / 100U);
        if (ph > 0U) {
            st7735_fill_rect(x, (uint16_t)(78U - ph), 2U, ph, th->pwr_bg);
        }

        if ((i & 1U) == 0U) {
            st7735_fill_rect(x, y_sp, 2U, 1U, COLOR_GRAY);
        }

        uint16_t t = temp_hist[idx];
        if (t > 450U) t = 450U;
        uint16_t ty = (uint16_t)(76U - ((uint32_t)t * 58U) / 450U);
        int32_t diff = (int32_t)target_c - (int32_t)t;
        uint16_t pcol = boost_sec > 0U ? COLOR_ORANGE :
                        (diff >= -3 && diff <= 3) ? COLOR_GREEN : COLOR_YELLOW;
        st7735_fill_rect(x, ty, 2U, 2U, pcol);
    }
}

void ui_draw_menu(const fw_settings_t *cfg, uint8_t cursor, uint8_t editing, uint8_t scroll)
{
    static const char *labels[MENU_ITEMS] = {
        "PD Volt   ",
        "Preset 1  ",
        "Preset 2  ",
        "Preset 3  ",
        "Tip Prof  ",
        "Tip Cal   ",
        "Boost +C  ",
        "Max Power ",
        "Sleep Time",
        "Sleep Temp",
        "Temp Step ",
        "Theme     ",
        "Freefall  ",
        "Brightness",
        "Buzzer    ",
        "Hand Mode ",
        "Unit      ",
        "Exit      "
    };
    static const char *pd_names[4]    = {"  9V", " 12V", " 15V", " 20V"};
    static const char *tip_names[4]   = {"   K", "   I", " BC2", "  B2"};
    static const char *theme_names[3] = {"Clsc", " Ice", "Ambr"};

    const ui_theme_t *th = ui_get_theme(cfg);

    /* Themed header bar */
    st7735_fill_rect(0U, 0U, LCD_WIDTH, 15U, th->panel);
    st7735_draw_string(48U, 4U, editing ? "Edit (-/+)" : "Settings  ", COLOR_WHITE, th->panel, 1U);

    /* 3 visible rows (20 px each) */
    for (uint8_t row = 0U; row < 3U; row++) {
        uint8_t idx = (uint8_t)(scroll + row);
        uint16_t y = (uint16_t)(17U + row * 21U);
        uint8_t sel = (idx == cursor);
        uint16_t bg = sel ? (editing ? th->preset_act : th->menu_sel) : COLOR_BLACK;
        uint16_t bdr = sel ? th->menu_bdr : th->panel;

        st7735_fill_rect(1U, y, 150U, 19U, bg);
        st7735_draw_rect(1U, y, 150U, 19U, bdr);

        if (idx >= MENU_ITEMS) {
            continue;
        }

        st7735_draw_string(5U, (uint16_t)(y + 6U), labels[idx], COLOR_WHITE, bg, 1U);

        char vbuf[10];
        const char *val_str = vbuf;
        switch (idx) {
        case 0:
            val_str = pd_names[cfg->pd_idx & 3U];
            break;
        case 1:
        case 2:
        case 3:
            ui_u32_to_str(ui_c_to_disp(cfg->preset[idx - 1U], cfg->unit_f), vbuf, 3U);
            vbuf[3] = cfg->unit_f ? 'F' : 'C';
            vbuf[4] = '\0';
            break;
        case 4:
            val_str = tip_names[cfg->tip_idx & 3U];
            break;
        case 5: {
            int8_t off = cfg->tip_offset[cfg->tip_idx & 3U];
            uint8_t mag = (uint8_t)(off < 0 ? -off : off);
            vbuf[0] = (off < 0) ? '-' : '+';
            vbuf[1] = (mag >= 10U) ? (char)('0' + (mag / 10U)) : '0';
            vbuf[2] = (char)('0' + (mag % 10U));
            vbuf[3] = 'C';
            vbuf[4] = '\0';
            break;
        }
        case 6:
            vbuf[0] = '+';
            vbuf[1] = (char)('0' + (cfg->boost_delta / 10U));
            vbuf[2] = (char)('0' + (cfg->boost_delta % 10U));
            vbuf[3] = 'C';
            vbuf[4] = '\0';
            break;
        case 7:
            ui_u32_to_str(cfg->max_power, vbuf, 3U);
            vbuf[3] = '%';
            vbuf[4] = '\0';
            break;
        case 8:
            if (cfg->sleep_sec == 0U) {
                val_str = " OFF";
            } else {
                ui_u32_to_str(cfg->sleep_sec, vbuf, 3U);
                vbuf[3] = 's';
                vbuf[4] = '\0';
            }
            break;
        case 9:
            ui_u32_to_str(ui_c_to_disp(cfg->sleep_temp, cfg->unit_f), vbuf, 3U);
            vbuf[3] = cfg->unit_f ? 'F' : 'C';
            vbuf[4] = '\0';
            break;
        case 10:
            ui_u32_to_str(cfg->temp_step, vbuf, 2U);
            vbuf[2] = 'C';
            vbuf[3] = ' ';
            vbuf[4] = '\0';
            break;
        case 11:
            val_str = theme_names[(cfg->theme < 3U) ? cfg->theme : 0U];
            break;
        case 12:
            val_str = cfg->freefall_on ? "  ON" : " OFF";
            break;
        case 13:
            ui_u32_to_str(cfg->brightness, vbuf, 3U);
            vbuf[3] = '%';
            vbuf[4] = '\0';
            break;
        case 14:
            val_str = cfg->buzzer_on ? "  ON" : " OFF";
            break;
        case 15:
            val_str = cfg->left_hand ? "Left" : "Rght";
            break;
        case 16:
            val_str = cfg->unit_f ? "   F" : "   C";
            break;
        default:
            val_str = "    ";
            break;
        }
        st7735_draw_string(118U, (uint16_t)(y + 6U), val_str, th->val_green, bg, 1U);
    }

    /* Right-side vertical scrollbar */
    st7735_fill_rect(154U, 17U, 4U, 61U, th->panel);
    uint16_t thumb_h = 14U;
    uint16_t thumb_y = (uint16_t)(17U + ((uint32_t)cursor * (61U - thumb_h)) / (MENU_ITEMS - 1U));
    st7735_fill_rect(154U, thumb_y, 4U, thumb_h, COLOR_WHITE);
}
