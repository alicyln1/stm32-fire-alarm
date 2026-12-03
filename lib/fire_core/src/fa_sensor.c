/**
 * @file    fa_sensor.c
 * @brief   ADC -> engineering unit conversion and plausibility checks.
 */
#include "fa_sensor.h"

#include <stddef.h>

#include "fa_config.h"

/* Generated table: k_ntc_adc_table[], NTC_TABLE_* macros. */
#include "ntc_table_data.inc"

int32_t fa_adc_to_mv(uint16_t raw)
{
    if (raw > FA_ADC_MAX_COUNT)
    {
        raw = (uint16_t)FA_ADC_MAX_COUNT;
    }
    /* Rounded integer division. */
    return (int32_t)(((uint32_t)raw * FA_ADC_VREF_MV + (FA_ADC_MAX_COUNT / 2U)) / FA_ADC_MAX_COUNT);
}

fa_reading_t fa_smoke_evaluate(uint16_t raw, bool adc_ok)
{
    fa_reading_t r;

    r.raw    = raw;
    r.value  = fa_adc_to_mv(raw);
    r.status = FA_SENSOR_OK;

    if (!adc_ok)
    {
        r.status = FA_SENSOR_ADC_ERROR;
    }
    else if (r.value < FA_SMOKE_OPEN_MV)
    {
        /* A powered MQ-2 always outputs a baseline voltage; ~0 V means the
         * line is open and the input pull-down is pulling it to GND. */
        r.status = FA_SENSOR_OPEN;
    }
    else
    {
        /* Intentionally NO upper fault limit: a saturated (very high) smoke
         * reading must still be able to raise the alarm. Flagging it as a
         * fault would suppress a real fire. */
    }

    return r;
}

fa_reading_t fa_temp_evaluate(uint16_t raw, bool adc_ok)
{
    fa_reading_t r;

    r.raw    = raw;
    r.value  = fa_ntc_adc_to_deci_celsius(raw);
    r.status = FA_SENSOR_OK;

    if (!adc_ok)
    {
        r.status = FA_SENSOR_ADC_ERROR;
    }
    else if (raw > FA_TEMP_OPEN_COUNT)
    {
        r.status = FA_SENSOR_OPEN;
    }
    else if (raw < FA_TEMP_SHORT_COUNT)
    {
        r.status = FA_SENSOR_SHORT;
    }
    else
    {
        /* plausible */
    }

    return r;
}

int32_t fa_ntc_adc_to_deci_celsius(uint16_t raw)
{
    /* Table is monotonically DECREASING (higher temperature -> lower count). */
    if (raw >= k_ntc_adc_table[0])
    {
        return NTC_TABLE_T_MIN_DC;
    }
    if (raw <= k_ntc_adc_table[NTC_TABLE_SIZE - 1U])
    {
        return NTC_TABLE_T_MIN_DC + ((int32_t)(NTC_TABLE_SIZE - 1U) * NTC_TABLE_T_STEP_DC);
    }

    for (uint32_t i = 1U; i < NTC_TABLE_SIZE; i++)
    {
        const int32_t hi = (int32_t)k_ntc_adc_table[i - 1U]; /* colder */
        const int32_t lo = (int32_t)k_ntc_adc_table[i];      /* warmer */

        if ((int32_t)raw >= lo)
        {
            const int32_t t_cold = NTC_TABLE_T_MIN_DC + ((int32_t)(i - 1U) * NTC_TABLE_T_STEP_DC);
            const int32_t span   = hi - lo;
            const int32_t delta  = hi - (int32_t)raw;
            /* Rounded linear interpolation. */
            return t_cold + ((delta * NTC_TABLE_T_STEP_DC) + (span / 2)) / span;
        }
    }

    /* Not reachable: covered by the range checks above. */
    return NTC_TABLE_T_MIN_DC;
}

uint16_t fa_ntc_deci_celsius_to_adc(int32_t deci_c)
{
    const int32_t t_max = NTC_TABLE_T_MIN_DC + ((int32_t)(NTC_TABLE_SIZE - 1U) * NTC_TABLE_T_STEP_DC);

    if (deci_c <= NTC_TABLE_T_MIN_DC)
    {
        return k_ntc_adc_table[0];
    }
    if (deci_c >= t_max)
    {
        return k_ntc_adc_table[NTC_TABLE_SIZE - 1U];
    }

    const uint32_t i      = (uint32_t)((deci_c - NTC_TABLE_T_MIN_DC) / NTC_TABLE_T_STEP_DC);
    const int32_t  t0     = NTC_TABLE_T_MIN_DC + ((int32_t)i * NTC_TABLE_T_STEP_DC);
    const int32_t  hi     = (int32_t)k_ntc_adc_table[i];
    const int32_t  lo     = (int32_t)k_ntc_adc_table[i + 1U];
    const int32_t  offset = deci_c - t0;

    return (uint16_t)(hi - (((hi - lo) * offset) + (NTC_TABLE_T_STEP_DC / 2)) / NTC_TABLE_T_STEP_DC);
}

const char *fa_sensor_status_str(fa_sensor_status_t status)
{
    switch (status)
    {
        case FA_SENSOR_OK:        return "OK";
        case FA_SENSOR_OPEN:      return "OPEN";
        case FA_SENSOR_SHORT:     return "SHORT";
        case FA_SENSOR_ADC_ERROR: return "ADC_ERR";
        default:                  return "?";
    }
}

const char *fa_sensor_name(fa_sensor_id_t id)
{
    switch (id)
    {
        case FA_SENSOR_SMOKE: return "SMOKE";
        case FA_SENSOR_TEMP:  return "TEMP";
        default:              return "?";
    }
}
