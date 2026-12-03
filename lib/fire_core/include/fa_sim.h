/**
 * @file    fa_sim.h
 * @brief   Scripted sensor data generator.
 *
 * Produces raw ADC counts as the real sensors would deliver them, following
 * a fixed 120 s scenario that is repeated forever:
 *
 *   t [s]     Smoke          Temperature      Expected system behaviour
 *   -------   ------------   --------------   ---------------------------------
 *     0- 9    600 mV         24 C             NORMAL
 *    10-11    600 mV         65 C (2 samples) spike rejected (only 2 of 3)
 *    12-19    600 mV         24 C             NORMAL
 *    20-34    ramp to 2400   24 C             ALARM (smoke) after 3 samples
 *    35-59    600 mV         24 C             ALARM latched -> reset accepted
 *    60-69    600 mV         NTC open         FAULT (temperature)
 *    70-79    600 mV         24 C             fault recovers -> NORMAL
 *    80-99    600 mV         ramp to 70 C     ALARM (temperature)
 *   100-119   600 mV         24 C             ALARM latched -> reset accepted
 *
 * Used by the `nucleo_c031c6_demo` firmware build (no sensors attached) and
 * by the host integration tests.
 */
#ifndef FA_SIM_H
#define FA_SIM_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FA_SIM_SCENARIO_LENGTH_S   (120U)

/**
 * @param t_s        Seconds since start (sample index).
 * @param smoke_raw  Output: smoke ADC count.
 * @param temp_raw   Output: temperature ADC count.
 */
void fa_sim_sample(uint32_t t_s, uint16_t *smoke_raw, uint16_t *temp_raw);

#ifdef __cplusplus
}
#endif

#endif /* FA_SIM_H */
