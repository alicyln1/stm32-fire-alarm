/**
 * @file    fa_indicator.c
 * @brief   LED / buzzer output patterns.
 */
#include "fa_indicator.h"

#define ALARM_LED_HALF_PERIOD_MS   (250U)   /* 2 Hz blink */
#define FAULT_LED_HALF_PERIOD_MS   (500U)   /* 1 Hz blink */
#define TEMPORAL3_CYCLE_MS         (4000U)
#define TEMPORAL3_PULSE_MS         (500U)
#define TEMPORAL3_PULSES           (3U)

static bool blink(uint32_t t_ms, uint32_t half_period_ms)
{
    /* Starts with the "on" phase so the reaction is visible immediately. */
    return ((t_ms / half_period_ms) % 2U) == 0U;
}

static bool temporal3(uint32_t t_ms)
{
    const uint32_t phase = t_ms % TEMPORAL3_CYCLE_MS;
    const uint32_t slot  = phase / TEMPORAL3_PULSE_MS; /* 0..7 */

    /* Slots 0, 2, 4 -> on ; 1, 3, 5, 6, 7 -> off */
    return (slot < (TEMPORAL3_PULSES * 2U)) && ((slot % 2U) == 0U);
}

fa_outputs_t fa_indicator_compute(fa_state_t state, bool fault_active, uint32_t t_ms)
{
    fa_outputs_t out = { false, false, false, false };

    switch (state)
    {
        case FA_STATE_NORMAL:
            out.led_normal = true;
            break;

        case FA_STATE_ALARM:
            out.led_alarm = blink(t_ms, ALARM_LED_HALF_PERIOD_MS);
            out.buzzer    = temporal3(t_ms);
            out.led_fault = fault_active;
            break;

        case FA_STATE_FAULT:
        default:
            /* Unknown state is treated as fault (fail-safe indication). */
            out.led_fault = blink(t_ms, FAULT_LED_HALF_PERIOD_MS);
            break;
    }

    return out;
}
