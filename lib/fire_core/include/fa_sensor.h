/**
 * @file    fa_sensor.h
 * @brief   Conversion of raw ADC samples into engineering units and
 *          per-sample plausibility (fault) checks.
 *
 * This module is hardware independent: it only receives numbers and is
 * unit tested on the host.
 */
#ifndef FA_SENSOR_H
#define FA_SENSOR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Sensor channels handled by the system. */
typedef enum
{
    FA_SENSOR_SMOKE = 0,
    FA_SENSOR_TEMP,
    FA_SENSOR_COUNT
} fa_sensor_id_t;

/** Validity of a single sample. */
typedef enum
{
    FA_SENSOR_OK = 0,      /**< Value is plausible and can be used         */
    FA_SENSOR_OPEN,        /**< Open circuit / disconnected sensor         */
    FA_SENSOR_SHORT,       /**< Line shorted to GND or supply              */
    FA_SENSOR_ADC_ERROR    /**< Peripheral error, no valid conversion      */
} fa_sensor_status_t;

/** One evaluated sample. */
typedef struct
{
    uint16_t           raw;     /**< Averaged ADC count (0..4095)             */
    int32_t            value;   /**< Smoke: mV, Temperature: 0.1 C            */
    fa_sensor_status_t status;  /**< Plausibility result                      */
} fa_reading_t;

/** Converts an ADC count to millivolts at the pin. */
int32_t fa_adc_to_mv(uint16_t raw);

/**
 * @brief  Evaluates a smoke sensor sample.
 * @param  raw       Averaged ADC count.
 * @param  adc_ok    false if the ADC driver reported an error.
 */
fa_reading_t fa_smoke_evaluate(uint16_t raw, bool adc_ok);

/**
 * @brief  Evaluates a temperature (NTC) sample.
 * @param  raw       Averaged ADC count.
 * @param  adc_ok    false if the ADC driver reported an error.
 */
fa_reading_t fa_temp_evaluate(uint16_t raw, bool adc_ok);

/**
 * @brief  Converts an NTC divider ADC count to temperature using the
 *         generated look-up table and linear interpolation.
 * @return Temperature in 0.1 C, clamped to the table range (-40..125 C).
 */
int32_t fa_ntc_adc_to_deci_celsius(uint16_t raw);

/** Inverse of fa_ntc_adc_to_deci_celsius(), used by the simulator/tests. */
uint16_t fa_ntc_deci_celsius_to_adc(int32_t deci_c);

/** Short human readable name of a status ("OK", "OPEN", ...). */
const char *fa_sensor_status_str(fa_sensor_status_t status);

/** Short name of a sensor channel ("SMOKE", "TEMP"). */
const char *fa_sensor_name(fa_sensor_id_t id);

#ifdef __cplusplus
}
#endif

#endif /* FA_SENSOR_H */
