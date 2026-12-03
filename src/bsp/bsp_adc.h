/**
 * @file    bsp_adc.h
 * @brief   ADC1 driver for the analog sensor inputs.
 */
#ifndef BSP_ADC_H
#define BSP_ADC_H

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief  Configures PA0/PA1 as analog inputs and ADC1 for single,
 *         software-triggered 12-bit conversions; runs the self calibration.
 */
void bsp_adc_init(void);

/**
 * @brief  Converts one channel FA_ADC_OVERSAMPLE times and averages.
 * @param  channel  ADC_CHANNEL_x.
 * @param  out      Averaged result (0..4095).
 * @return true on success, false if the peripheral reported an error or a
 *         timeout (the caller treats this as a sensor fault).
 */
bool bsp_adc_read(uint32_t channel, uint16_t *out);

#endif /* BSP_ADC_H */
