#include "flash_cfg.h"
#include "n32g43x.h"
#include "hardware.h"

#define CFG_MAGIC   0x48533032U /* "HS02" */
#define CFG_VERSION 2U
#define CFG_WORDS   24U

static uint32_t cfg_checksum(const uint32_t *words)
{
    uint32_t sum = 0x5A5A5A5AU;
    for (uint8_t i = 0U; i < (CFG_WORDS - 1U); i++) {
        sum ^= words[i];
        sum = (sum << 3) | (sum >> 29);
        sum += 0x9E3779B9U;
    }
    return sum;
}

static uint8_t flash_wait_ready(uint32_t timeout)
{
    while ((FLASH->STS & 1U) != 0U) {
        if (timeout-- == 0U) {
            return 0U;
        }
    }
    return 1U;
}

static void flash_unlock(void)
{
    FLASH->KEY = 0x45670123U;
    FLASH->KEY = 0xCDEF89ABU;
}

static void flash_lock(void)
{
    FLASH->CTRL |= 0x80U;
}

static uint8_t flash_erase_page(uint32_t addr)
{
    /* Hard guard: only allow erasing the dedicated custom settings page */
    if (addr != CUSTOM_CFG_FLASH_ADDR) {
        return 0U;
    }
    FLASH->STS |= 0x7CU;
    if (!flash_wait_ready(0xB0000U)) {
        return 0U;
    }
    FLASH->CTRL |= 0x02U; /* PER */
    FLASH->ADD   = addr;
    FLASH->CTRL |= 0x40U; /* START */
    uint8_t ok = flash_wait_ready(0xB0000U);
    FLASH->CTRL &= 0x3FFDU;
    return ok;
}

static uint8_t flash_program_word(uint32_t addr, uint32_t val)
{
    /* Hard guard: only allow writing inside 0x0801F000..0x0801F7FC */
    if ((addr < CUSTOM_CFG_FLASH_ADDR) || (addr > (CUSTOM_CFG_FLASH_ADDR + 0x7FCU)) || ((addr & 3U) != 0U)) {
        return 0U;
    }
    FLASH->STS |= 0x7CU;
    if (!flash_wait_ready(0x2000U)) {
        return 0U;
    }
    FLASH->CTRL |= 0x01U; /* PG */
    *(volatile uint32_t *)addr = val;
    uint8_t ok = flash_wait_ready(0x2000U);
    FLASH->CTRL &= 0x3FFEU;
    return ok;
}

uint8_t flash_settings_load(fw_settings_t *cfg)
{
    const volatile uint32_t *flash_words = (const volatile uint32_t *)CUSTOM_CFG_FLASH_ADDR;
    uint32_t words[CFG_WORDS];

    for (uint8_t i = 0U; i < CFG_WORDS; i++) {
        words[i] = flash_words[i];
    }

    if (words[0] != CFG_MAGIC || words[1] != CFG_VERSION) {
        return 0U;
    }
    if (words[CFG_WORDS - 1U] != cfg_checksum(words)) {
        return 0U;
    }

    /* Validate bounds before applying */
    if (words[2] > 3U) return 0U;
    if (words[3] < 100U || words[3] > 450U) return 0U;
    if (words[4] < 100U || words[4] > 450U) return 0U;
    if (words[5] < 100U || words[5] > 450U) return 0U;
    if (words[6] < 20U  || words[6] > 100U) return 0U;
    if (words[7] > 300U) return 0U;
    if (words[8] < 100U || words[8] > 200U) return 0U;
    if (words[9] != 1U && words[9] != 5U && words[9] != 10U) return 0U;
    if (words[10] < 20U || words[10] > 100U) return 0U;
    if (words[14] > 2U) return 0U; /* theme */
    if (words[15] > 3U) return 0U; /* tip_idx */
    for (uint8_t t = 0U; t < 4U; t++) {
        int32_t off = (int32_t)words[16U + t];
        if (off < -50 || off > 50) return 0U;
    }
    if (words[20] != 20U && words[20] != 30U && words[20] != 40U && words[20] != 50U) return 0U;

    cfg->pd_idx      = (uint8_t)words[2];
    cfg->preset[0]   = (uint16_t)words[3];
    cfg->preset[1]   = (uint16_t)words[4];
    cfg->preset[2]   = (uint16_t)words[5];
    cfg->max_power   = (uint8_t)words[6];
    cfg->sleep_sec   = (uint16_t)words[7];
    cfg->sleep_temp  = (uint16_t)words[8];
    cfg->temp_step   = (uint8_t)words[9];
    cfg->brightness  = (uint8_t)words[10];
    cfg->buzzer_on   = (uint8_t)(words[11] ? 1U : 0U);
    cfg->left_hand   = (uint8_t)(words[12] ? 1U : 0U);
    cfg->unit_f      = (uint8_t)(words[13] ? 1U : 0U);
    cfg->theme       = (uint8_t)words[14];
    cfg->tip_idx     = (uint8_t)words[15];
    for (uint8_t t = 0U; t < 4U; t++) {
        cfg->tip_offset[t] = (int8_t)(int32_t)words[16U + t];
    }
    cfg->boost_delta = (uint8_t)words[20];
    cfg->freefall_on = (uint8_t)(words[21] ? 1U : 0U);

    return 1U;
}

uint8_t flash_settings_save(const fw_settings_t *cfg)
{
    uint32_t words[CFG_WORDS];

    heater_off();
    iwdg_feed();

    words[0]  = CFG_MAGIC;
    words[1]  = CFG_VERSION;
    words[2]  = cfg->pd_idx;
    words[3]  = cfg->preset[0];
    words[4]  = cfg->preset[1];
    words[5]  = cfg->preset[2];
    words[6]  = cfg->max_power;
    words[7]  = cfg->sleep_sec;
    words[8]  = cfg->sleep_temp;
    words[9]  = cfg->temp_step;
    words[10] = cfg->brightness;
    words[11] = cfg->buzzer_on;
    words[12] = cfg->left_hand;
    words[13] = cfg->unit_f;
    words[14] = cfg->theme;
    words[15] = cfg->tip_idx;
    for (uint8_t t = 0U; t < 4U; t++) {
        words[16U + t] = (uint32_t)(int32_t)cfg->tip_offset[t];
    }
    words[20] = cfg->boost_delta;
    words[21] = cfg->freefall_on;
    words[22] = 0U;
    words[23] = cfg_checksum(words);

    flash_unlock();

    uint8_t ok = flash_erase_page(CUSTOM_CFG_FLASH_ADDR);
    for (uint8_t i = 0U; i < CFG_WORDS && ok; i++) {
        ok = flash_program_word(CUSTOM_CFG_FLASH_ADDR + ((uint32_t)i * 4U), words[i]);
    }

    flash_lock();
    iwdg_feed();

    if (!ok) {
        return 0U;
    }

    /* Verify read-back */
    const volatile uint32_t *flash_words = (const volatile uint32_t *)CUSTOM_CFG_FLASH_ADDR;
    for (uint8_t i = 0U; i < CFG_WORDS; i++) {
        if (flash_words[i] != words[i]) {
            return 0U;
        }
    }

    return 1U;
}
