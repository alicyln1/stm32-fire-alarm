/**
 * @file    sensor_source.c
 * @brief   ADC or simulator based sensor data source.
 */
#include "sensor_source.h"

#include "bsp/bsp_board.h"

#if (FA_CFG_SENSOR_SOURCE_SIM == 1)
#include "fa_sim.h"
#else
#include "bsp/bsp_adc.h"
#endif

void sensor_source_init(void)
{
#if (FA_CFG_SENSOR_SOURCE_SIM == 0)
    bsp_adc_init();
#endif
}

void sensor_source_read(uint32_t sample_index, fa_reading_t *out)
{
    uint16_t smoke_raw = 0U;
    uint16_t temp_raw  = 0U;
    bool     smoke_ok;
    bool     temp_ok;

#if (FA_CFG_SENSOR_SOURCE_SIM == 1)
    fa_sim_sample(sample_index, &smoke_raw, &temp_raw);
    smoke_ok = true;
    temp_ok  = true;
#else
    (void)sample_index;
    smoke_ok = bsp_adc_read(SMOKE_ADC_CHANNEL, &smoke_raw);
    temp_ok  = bsp_adc_read(TEMP_ADC_CHANNEL, &temp_raw);
#endif

    out[FA_SENSOR_SMOKE] = fa_smoke_evaluate(smoke_raw, smoke_ok);
    out[FA_SENSOR_TEMP]  = fa_temp_evaluate(temp_raw, temp_ok);
}

const char *sensor_source_name(void)
{
#if (FA_CFG_SENSOR_SOURCE_SIM == 1)
    return "SIMULATED (scripted scenario)";
#else
    return "ADC (PA0 smoke, PA1 temperature)";
#endif
}
