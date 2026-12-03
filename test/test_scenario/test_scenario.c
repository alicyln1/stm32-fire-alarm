/**
 * @file    test_scenario.c
 * @brief   Integration test: runs the complete scripted scenario (fa_sim)
 *          through sensor evaluation and the alarm state machine, exactly
 *          like the firmware main loop does, and checks the system state
 *          second by second.
 */
#include <stdio.h>
#include <unity.h>

#include "fa_alarm.h"
#include "fa_sensor.h"
#include "fa_sim.h"

static fa_alarm_t s_ctx;
static fa_state_t s_trace[FA_SIM_SCENARIO_LENGTH_S + 1U];

void setUp(void)
{
    fa_alarm_init(&s_ctx, NULL);
}

void tearDown(void) {}

static void step(uint32_t t)
{
    uint16_t     smoke_raw;
    uint16_t     temp_raw;
    fa_reading_t r[FA_SENSOR_COUNT];

    fa_sim_sample(t, &smoke_raw, &temp_raw);
    r[FA_SENSOR_SMOKE] = fa_smoke_evaluate(smoke_raw, true);
    r[FA_SENSOR_TEMP]  = fa_temp_evaluate(temp_raw, true);
    (void)fa_alarm_process(&s_ctx, r);
}

/* Runs the scenario; the operator presses reset at the given seconds. */
static void run(const uint32_t *reset_at, uint32_t n_resets, fa_reset_result_t *results)
{
    uint32_t k = 0U;
    for (uint32_t t = 1U; t <= FA_SIM_SCENARIO_LENGTH_S; t++)
    {
        step(t);
        if ((k < n_resets) && (reset_at[k] == t))
        {
            results[k] = fa_alarm_request_reset(&s_ctx);
            k++;
        }
        s_trace[t] = fa_alarm_state(&s_ctx);
    }
}

static void assert_state_range(uint32_t from, uint32_t to, fa_state_t expected)
{
    for (uint32_t t = from; t <= to; t++)
    {
        char msg[32];
        (void)snprintf(msg, sizeof(msg), "t = %u s", (unsigned)t);
        TEST_ASSERT_EQUAL_MESSAGE(expected, s_trace[t], msg);
    }
}

static void test_full_scenario_with_operator(void)
{
    /* t=25: reset while smoke is still high  -> rejected
     * t=50: reset after smoke cleared         -> accepted
     * t=95: reset while temperature is high   -> rejected
     * t=110: reset after temperature cleared  -> accepted */
    const uint32_t    resets[] = { 25U, 50U, 95U, 110U };
    fa_reset_result_t res[4]   = { FA_RESET_NOT_IN_ALARM };

    run(resets, 4U, res);

    /* Normal start, 2-sample temperature spike at t=10..11 is rejected. */
    assert_state_range(1U, 19U, FA_STATE_NORMAL);

    /* Smoke ramp 20..24 s, alarm level crossed at t=22 -> 3rd sample t=24. */
    assert_state_range(20U, 23U, FA_STATE_NORMAL);
    assert_state_range(24U, 49U, FA_STATE_ALARM);
    TEST_ASSERT_EQUAL(FA_RESET_REJECTED_ACTIVE, res[0]);
    TEST_ASSERT_EQUAL(FA_RESET_ACCEPTED, res[1]);
    assert_state_range(50U, 60U, FA_STATE_NORMAL);

    /* NTC open 60..69 s: fault after 2 invalid samples. */
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, s_trace[60]);
    assert_state_range(61U, 71U, FA_STATE_FAULT);
    /* Recovery after 3 valid samples (70, 71, 72). */
    assert_state_range(72U, 89U, FA_STATE_NORMAL);

    /* Temperature ramp 80..90 s; >= 57 C from t=88 -> alarm at t=90. */
    assert_state_range(90U, 109U, FA_STATE_ALARM);
    TEST_ASSERT_EQUAL(FA_RESET_REJECTED_ACTIVE, res[2]);
    TEST_ASSERT_EQUAL(FA_RESET_ACCEPTED, res[3]);
    assert_state_range(110U, 120U, FA_STATE_NORMAL);
}

static void test_scenario_without_operator_stays_in_alarm(void)
{
    run(NULL, 0U, NULL);
    /* Latched from the first alarm onwards, even during the sensor fault. */
    assert_state_range(24U, 120U, FA_STATE_ALARM);
}

static void test_fault_recovery_timing(void)
{
    run(NULL, 0U, NULL);
    TEST_ASSERT_FALSE(s_ctx.ch[FA_SENSOR_TEMP].faulted);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_full_scenario_with_operator);
    RUN_TEST(test_scenario_without_operator_stays_in_alarm);
    RUN_TEST(test_fault_recovery_timing);
    return UNITY_END();
}
