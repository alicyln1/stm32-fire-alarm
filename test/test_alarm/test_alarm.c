/**
 * @file    test_alarm.c
 * @brief   Unit tests: alarm state machine (confirmation, latching, reset,
 *          fault handling, priorities).
 */
#include <unity.h>

#include "fa_alarm.h"
#include "fa_config.h"

static fa_alarm_t s_ctx;

/* Thresholds used by the tests (independent of the product defaults). */
static const fa_threshold_t k_thr[FA_SENSOR_COUNT] = {
    [FA_SENSOR_SMOKE] = { .alarm_level = 1500, .clear_level = 1300 },
    [FA_SENSOR_TEMP]  = { .alarm_level = 570,  .clear_level = 520  },
};

#define SMOKE_LOW   (600)
#define SMOKE_HIGH  (2000)
#define SMOKE_BAND  (1400)  /* between clear and alarm level */
#define TEMP_LOW    (240)
#define TEMP_HIGH   (650)

static fa_reading_t ok(int32_t value)
{
    fa_reading_t r = { .raw = 1000U, .value = value, .status = FA_SENSOR_OK };
    return r;
}

static fa_reading_t bad(fa_sensor_status_t status)
{
    fa_reading_t r = { .raw = 0U, .value = 0, .status = status };
    return r;
}

static uint32_t feed(fa_reading_t smoke, fa_reading_t temp)
{
    fa_reading_t r[FA_SENSOR_COUNT];
    r[FA_SENSOR_SMOKE] = smoke;
    r[FA_SENSOR_TEMP]  = temp;
    return fa_alarm_process(&s_ctx, r);
}

static uint32_t feed_n(uint32_t n, fa_reading_t smoke, fa_reading_t temp)
{
    uint32_t evt = 0U;
    for (uint32_t i = 0U; i < n; i++)
    {
        evt |= feed(smoke, temp);
    }
    return evt;
}

void setUp(void)
{
    fa_alarm_init(&s_ctx, k_thr);
}

void tearDown(void) {}

/* ------------------------------------------------------------------------- */
/* Basic behaviour                                                           */
/* ------------------------------------------------------------------------- */
static void test_starts_in_normal(void)
{
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
    feed_n(10U, ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_default_thresholds_are_used_when_null(void)
{
    fa_alarm_init(&s_ctx, NULL);
    TEST_ASSERT_EQUAL_INT32(FA_SMOKE_ALARM_MV, s_ctx.thr[FA_SENSOR_SMOKE].alarm_level);
    TEST_ASSERT_EQUAL_INT32(FA_TEMP_ALARM_DC, s_ctx.thr[FA_SENSOR_TEMP].alarm_level);
}

/* ------------------------------------------------------------------------- */
/* 3-sample confirmation (false alarm rejection)                             */
/* ------------------------------------------------------------------------- */
static void test_alarm_requires_three_consecutive_samples(void)
{
    TEST_ASSERT_EQUAL_UINT32(0U, feed(ok(SMOKE_LOW), ok(TEMP_HIGH)) & FA_EVT_ALARM_RAISED);
    TEST_ASSERT_EQUAL_UINT32(0U, feed(ok(SMOKE_LOW), ok(TEMP_HIGH)) & FA_EVT_ALARM_RAISED);
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));

    const uint32_t evt = feed(ok(SMOKE_LOW), ok(TEMP_HIGH));
    TEST_ASSERT_BITS_HIGH(FA_EVT_ALARM_RAISED | FA_EVT_STATE_CHANGED, evt);
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
    TEST_ASSERT_EQUAL_HEX8(1U << FA_SENSOR_TEMP, s_ctx.alarm_cause);
}

static void test_two_sample_spike_is_rejected(void)
{
    feed_n(2U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_LOW), ok(TEMP_LOW));
    feed_n(2U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_value_equal_to_threshold_counts_as_exceeded(void)
{
    feed_n(FA_ALARM_CONFIRM_COUNT, ok(1500), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_invalid_sample_breaks_the_sequence(void)
{
    feed_n(2U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(bad(FA_SENSOR_ADC_ERROR), ok(TEMP_LOW));
    feed_n(2U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_counters_are_per_sensor(void)
{
    /* Smoke and temperature alternate above threshold: no sensor reaches 3. */
    feed(ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_LOW), ok(TEMP_HIGH));
    feed(ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_LOW), ok(TEMP_HIGH));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_both_sensors_reported_as_cause(void)
{
    feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_HIGH));
    TEST_ASSERT_EQUAL_HEX8((1U << FA_SENSOR_SMOKE) | (1U << FA_SENSOR_TEMP), s_ctx.alarm_cause);
}

static void test_alarm_raised_event_only_once(void)
{
    TEST_ASSERT_BITS_HIGH(FA_EVT_ALARM_RAISED, feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_LOW)));
    TEST_ASSERT_BITS_LOW(FA_EVT_ALARM_RAISED, feed_n(5U, ok(SMOKE_HIGH), ok(TEMP_LOW)));
}

/* ------------------------------------------------------------------------- */
/* Latching and reset                                                        */
/* ------------------------------------------------------------------------- */
static void test_alarm_is_latched(void)
{
    feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed_n(20U, ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_reset_rejected_while_condition_active(void)
{
    feed_n(5U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_RESET_REJECTED_ACTIVE, fa_alarm_request_reset(&s_ctx));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_reset_rejected_inside_hysteresis_band(void)
{
    feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_BAND), ok(TEMP_LOW)); /* below alarm, above clear level */
    TEST_ASSERT_EQUAL(FA_RESET_REJECTED_ACTIVE, fa_alarm_request_reset(&s_ctx));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_reset_accepted_when_condition_gone(void)
{
    feed_n(3U, ok(SMOKE_LOW), ok(TEMP_HIGH));
    feed(ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_RESET_ACCEPTED, fa_alarm_request_reset(&s_ctx));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
    TEST_ASSERT_EQUAL_HEX8(0U, s_ctx.alarm_cause);
}

static void test_reset_restarts_confirmation(void)
{
    /* After a reset, a new alarm again needs 3 fresh samples. */
    feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed(ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_RESET_ACCEPTED, fa_alarm_request_reset(&s_ctx));
    feed_n(2U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
    feed(ok(SMOKE_HIGH), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_reset_outside_alarm_is_ignored(void)
{
    feed(ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_RESET_NOT_IN_ALARM, fa_alarm_request_reset(&s_ctx));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

/* ------------------------------------------------------------------------- */
/* Fault handling                                                            */
/* ------------------------------------------------------------------------- */
static void test_single_invalid_sample_is_not_a_fault(void)
{
    feed(ok(SMOKE_LOW), bad(FA_SENSOR_OPEN));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_fault_confirmed_and_recovered(void)
{
    const uint32_t evt = feed_n(FA_FAULT_CONFIRM_COUNT, ok(SMOKE_LOW), bad(FA_SENSOR_OPEN));
    TEST_ASSERT_BITS_HIGH(FA_EVT_FAULT_RAISED | FA_EVT_STATE_CHANGED, evt);
    TEST_ASSERT_EQUAL(FA_STATE_FAULT, fa_alarm_state(&s_ctx));
    TEST_ASSERT_TRUE(fa_alarm_channel_faulted(&s_ctx, FA_SENSOR_TEMP));
    TEST_ASSERT_FALSE(fa_alarm_channel_faulted(&s_ctx, FA_SENSOR_SMOKE));

    feed_n(FA_FAULT_RECOVER_COUNT - 1U, ok(SMOKE_LOW), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_FAULT, fa_alarm_state(&s_ctx));

    TEST_ASSERT_BITS_HIGH(FA_EVT_FAULT_CLEARED, feed(ok(SMOKE_LOW), ok(TEMP_LOW)));
    TEST_ASSERT_EQUAL(FA_STATE_NORMAL, fa_alarm_state(&s_ctx));
}

static void test_shorted_ntc_cannot_raise_alarm(void)
{
    /* A shorted NTC would read as extreme heat. It must produce FAULT,
     * never ALARM. The sensor module marks such samples as invalid. */
    fa_reading_t shorted = { .raw = 0U, .value = 1250, .status = FA_SENSOR_SHORT };
    feed_n(10U, ok(SMOKE_LOW), shorted);
    TEST_ASSERT_EQUAL(FA_STATE_FAULT, fa_alarm_state(&s_ctx));
}

static void test_alarm_has_priority_over_fault(void)
{
    feed_n(3U, ok(SMOKE_HIGH), bad(FA_SENSOR_OPEN));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
    TEST_ASSERT_TRUE(fa_alarm_channel_faulted(&s_ctx, FA_SENSOR_TEMP));
}

static void test_fault_during_alarm_keeps_alarm(void)
{
    feed_n(3U, ok(SMOKE_HIGH), ok(TEMP_LOW));
    feed_n(5U, bad(FA_SENSOR_OPEN), ok(TEMP_LOW));
    TEST_ASSERT_EQUAL(FA_STATE_ALARM, fa_alarm_state(&s_ctx));
}

static void test_reset_with_faulted_sensor_goes_to_fault(void)
{
    feed_n(3U, ok(SMOKE_LOW), ok(TEMP_HIGH));
    feed_n(3U, ok(SMOKE_LOW), bad(FA_SENSOR_OPEN)); /* temp line cut */
    TEST_ASSERT_EQUAL(FA_RESET_ACCEPTED, fa_alarm_request_reset(&s_ctx));
    TEST_ASSERT_EQUAL(FA_STATE_FAULT, fa_alarm_state(&s_ctx));
}

static void test_null_arguments_are_safe(void)
{
    fa_alarm_init(NULL, NULL);
    TEST_ASSERT_EQUAL_UINT32(FA_EVT_NONE, fa_alarm_process(NULL, NULL));
    TEST_ASSERT_EQUAL_UINT32(FA_EVT_NONE, fa_alarm_process(&s_ctx, NULL));
    TEST_ASSERT_EQUAL(FA_RESET_NOT_IN_ALARM, fa_alarm_request_reset(NULL));
    TEST_ASSERT_EQUAL(FA_STATE_FAULT, fa_alarm_state(NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_starts_in_normal);
    RUN_TEST(test_default_thresholds_are_used_when_null);
    RUN_TEST(test_alarm_requires_three_consecutive_samples);
    RUN_TEST(test_two_sample_spike_is_rejected);
    RUN_TEST(test_value_equal_to_threshold_counts_as_exceeded);
    RUN_TEST(test_invalid_sample_breaks_the_sequence);
    RUN_TEST(test_counters_are_per_sensor);
    RUN_TEST(test_both_sensors_reported_as_cause);
    RUN_TEST(test_alarm_raised_event_only_once);
    RUN_TEST(test_alarm_is_latched);
    RUN_TEST(test_reset_rejected_while_condition_active);
    RUN_TEST(test_reset_rejected_inside_hysteresis_band);
    RUN_TEST(test_reset_accepted_when_condition_gone);
    RUN_TEST(test_reset_restarts_confirmation);
    RUN_TEST(test_reset_outside_alarm_is_ignored);
    RUN_TEST(test_single_invalid_sample_is_not_a_fault);
    RUN_TEST(test_fault_confirmed_and_recovered);
    RUN_TEST(test_shorted_ntc_cannot_raise_alarm);
    RUN_TEST(test_alarm_has_priority_over_fault);
    RUN_TEST(test_fault_during_alarm_keeps_alarm);
    RUN_TEST(test_reset_with_faulted_sensor_goes_to_fault);
    RUN_TEST(test_null_arguments_are_safe);
    return UNITY_END();
}
