/**
 * @file    fa_indicator.h
 * @brief   Maps the system state to LED / buzzer output patterns.
 *
 *   State   | Green LED | Red LED       | Yellow LED    | Buzzer
 *   --------+-----------+---------------+---------------+---------------------
 *   NORMAL  | on        | off           | off           | off
 *   ALARM   | off       | blink 2 Hz    | on if a fault | temporal-3 pattern
 *   FAULT   | off       | off           | blink 1 Hz    | off
 *
 * Temporal-3 (ISO 8201 evacuation signal): 3 x (0.5 s on / 0.5 s off)
 * followed by 1.5 s pause, repeated -> 4 s cycle.
 *
 * Pure function of (state, time) -> no hardware access, unit testable.
 */
#ifndef FA_INDICATOR_H
#define FA_INDICATOR_H

#include <stdbool.h>
#include <stdint.h>

#include "fa_alarm.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    bool led_normal;   /**< Green  */
    bool led_alarm;    /**< Red    */
    bool led_fault;    /**< Yellow */
    bool buzzer;
} fa_outputs_t;

/**
 * @param state        Current system state.
 * @param fault_active true if any sensor has a confirmed fault (shown on the
 *                     yellow LED even while the alarm is latched).
 * @param t_ms         Milliseconds since the current state was entered.
 */
fa_outputs_t fa_indicator_compute(fa_state_t state, bool fault_active, uint32_t t_ms);

#ifdef __cplusplus
}
#endif

#endif /* FA_INDICATOR_H */
