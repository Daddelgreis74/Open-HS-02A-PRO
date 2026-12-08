#ifndef ADC_H
#define ADC_H

#include <stdint.h>

#define ADC_CH_TIP   2U  /* PA2: Thermocouple OpAmp */
#define ADC_CH_VBUS  9U  /* PB1: VBUS Voltage Divider */

void adc_init(void);
void adc_load_factory_cal(void);
uint16_t adc_read_channel(uint8_t ch);
uint32_t adc_read_vbus_mv(void);
float adc_raw_to_temp_c(uint16_t raw);

#endif /* ADC_H */
