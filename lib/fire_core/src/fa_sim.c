/**
 * @file    fa_sim.c
 * @brief   Scripted sensor data generator (see fa_sim.h for the scenario).
 */
#include "fa_sim.h"

#include <stddef.h>

#include "fa_config.h"
#include "fa_sensor.h"

#define SMOKE_BASE_MV    (600)
#define SMOKE_PEAK_MV    (2400)
#define TEMP_BASE_DC     (240)
#define TEMP_SPIKE_DC    (650)
#define TEMP_PEAK_DC     (700)

static uint16_t mv_to_adc(int32_t mv)
{
    if (mv <= 0)
    {
        return 0U;
    }
    if (mv >= (int32_t)FA_ADC_VREF_MV)
    {
        return (uint16_t)FA_ADC_MAX_COUNT;
    }
    return (uint16_t)(((uint32_t)mv * FA_ADC_MAX_COUNT + (FA_ADC_VREF_MV / 2U)) / FA_ADC_VREF_MV);
}

/* Linear ramp from a to b over [t0, t1], held at b afterwards. */
static int32_t ramp(uint32_t t, uint32_t t0, uint32_t t1, int32_t a, int32_t b)
{
    if (t <= t0)
    {
        return a;
    }
    if (t >= t1)
    {
        return b;
    }
    return a + ((b - a) * (int32_t)(t - t0)) / (int32_t)(t1 - t0);
}

void fa_sim_sample(uint32_t t_s, uint16_t *smoke_raw, uint16_t *temp_raw)
{
    const uint32_t t = t_s % FA_SIM_SCENARIO_LENGTH_S;

    int32_t  smoke_mv = SMOKE_BASE_MV;
    int32_t  temp_dc  = TEMP_BASE_DC;
    uint16_t temp_adc = 0U;
    int      temp_open = 0;

    if ((t >= 10U) && (t <= 11U))
    {
        temp_dc = TEMP_SPIKE_DC;
    }
    else if ((t >= 20U) && (t <= 34U))
    {
        smoke_mv = ramp(t, 20U, 24U, SMOKE_BASE_MV, SMOKE_PEAK_MV);
    }
    else if ((t >= 60U) && (t <= 69U))
    {
        temp_open = 1;
    }
    else if ((t >= 80U) && (t <= 99U))
    {
        temp_dc = ramp(t, 80U, 90U, TEMP_BASE_DC, TEMP_PEAK_DC);
    }
    else
    {
        /* baseline */
    }

    temp_adc = (temp_open != 0) ? (uint16_t)FA_ADC_MAX_COUNT : fa_ntc_deci_celsius_to_adc(temp_dc);

    if (smoke_raw != NULL)
    {
        *smoke_raw = mv_to_adc(smoke_mv);
    }
    if (temp_raw != NULL)
    {
        *temp_raw = temp_adc;
    }
}
