#ifndef FLASH_CFG_H
#define FLASH_CFG_H

#include <stdint.h>
#include "ui.h"

#define CUSTOM_CFG_FLASH_ADDR 0x0801F000U

uint8_t flash_settings_load(fw_settings_t *cfg);
uint8_t flash_settings_save(const fw_settings_t *cfg);

#endif /* FLASH_CFG_H */
