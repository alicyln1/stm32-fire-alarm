/**
 * @file    sensor_source.h
 * @brief   Provides one evaluated sample per sensor, either from the ADC
 *          or from the scripted simulator (FA_CFG_SENSOR_SOURCE_SIM).
 *
 * The rest of the application does not know where the data comes from.
 */
#ifndef SENSOR_SOURCE_H
#define SENSOR_SOURCE_H

#include <stdint.h>

#include "fa_sensor.h"

/** Initializes the selected data source. */
void sensor_source_init(void);

/**
 * @brief  Acquires and evaluates all sensors.
 * @param  sample_index  Number of the current sample (used by the simulator).
 * @param  out           Array of FA_SENSOR_COUNT readings.
 */
void sensor_source_read(uint32_t sample_index, fa_reading_t *out);

/** Human readable name of the active source, for the boot banner. */
const char *sensor_source_name(void);

#endif /* SENSOR_SOURCE_H */
