/**
 * @file    test_output.c
 * @brief   Unit tests: LED/buzzer patterns and UART telemetry formatting.
 */
#include <string.h>
#include <unity.h>

#include "fa_alarm.h"
#include "fa_indicator.h"
#include "fa_telemetry.h"

void setUp(void) {}
void tearDown(void) {}

/* ------------------------------------------------------------------------- */
/* Indicator                                                                 */
/* ------------------------------------------------------------------------- */
static void test_normal_pattern(void)
{
    const fa_outputs_t o = fa_indicator_compute(FA_STATE_NORMAL, false, 12345U);
    TEST_ASSERT_TRUE(o.led_normal);
    TEST_ASSERT_FALSE(o.led_alarm);
    TEST_ASSERT_FALSE(o.led_fault);
    TEST_ASSERT_FALSE(o.buzzer);
}

static void test_alarm_led_blinks_2hz(void)
{
    TEST_ASSERT_TRUE(fa_indicator_compute(FA_STATE_ALARM, false, 0U).led_alarm);
    TEST_ASSERT_TRUE(fa_indicator_compute(FA_STATE_ALARM, false, 249U).led_alarm);
    TEST_ASSERT_FALSE(fa_indicator_compute(FA_STATE_ALARM, false, 250U).led_alarm);
    TEST_ASSERT_TRUE(fa_indicator_compute(FA_STATE_ALARM, false, 500U).led_alarm);
    TEST_ASSERT_FALSE(fa_indicator_compute(FA_STATE_ALARM, false, 0U).led_normal);
}

static void test_alarm_buzzer_temporal3(void)
{
    /* on: 0-0.5, 1.0-1.5, 2.0-2.5 s ; off: rest of the 4 s cycle */
    const uint32_t on_times[]  = { 0U, 499U, 1000U, 1499U, 2000U, 2499U, 4000U };
    const uint32_t off_times[] = { 500U, 999U, 1500U, 2500U, 3000U, 3999U };

    for (size_t i = 0; i < sizeof(on_times) / sizeof(on_times[0]); i++)
    {
        TEST_ASSERT_TRUE(fa_indicator_compute(FA_STATE_ALARM, false, on_times[i]).buzzer);
    }
    for (size_t i = 0; i < sizeof(off_times) / sizeof(off_times[0]); i++)
    {
        TEST_ASSERT_FALSE(fa_indicator_compute(FA_STATE_ALARM, false, off_times[i]).buzzer);
    }
}

static void test_alarm_shows_fault_led_if_sensor_faulty(void)
{
    TEST_ASSERT_TRUE(fa_indicator_compute(FA_STATE_ALARM, true, 300U).led_fault);
    TEST_ASSERT_FALSE(fa_indicator_compute(FA_STATE_ALARM, false, 300U).led_fault);
}

static void test_fault_pattern(void)
{
    const fa_outputs_t a = fa_indicator_compute(FA_STATE_FAULT, true, 0U);
    const fa_outputs_t b = fa_indicator_compute(FA_STATE_FAULT, true, 500U);
    TEST_ASSERT_TRUE(a.led_fault);
    TEST_ASSERT_FALSE(b.led_fault);
    TEST_ASSERT_FALSE(a.buzzer);
    TEST_ASSERT_FALSE(a.led_alarm);
    TEST_ASSERT_FALSE(a.led_normal);
}

static void test_invalid_state_is_shown_as_fault(void)
{
    const fa_outputs_t o = fa_indicator_compute((fa_state_t)99, false, 0U);
    TEST_ASSERT_TRUE(o.led_fault);
    TEST_ASSERT_FALSE(o.led_normal);
}

/* ------------------------------------------------------------------------- */
/* Telemetry                                                                 */
/* ------------------------------------------------------------------------- */
static void test_deci_formatting(void)
{
    char b[16];
    fa_telemetry_deci(b, sizeof(b), 248);
    TEST_ASSERT_EQUAL_STRING("24.8", b);
    fa_telemetry_deci(b, sizeof(b), -5);
    TEST_ASSERT_EQUAL_STRING("-0.5", b);
    fa_telemetry_deci(b, sizeof(b), -400);
    TEST_ASSERT_EQUAL_STRING("-40.0", b);
    fa_telemetry_deci(b, sizeof(b), 0);
    TEST_ASSERT_EQUAL_STRING("0.0", b);
}

static void test_cause_formatting(void)
{
    char b[24];
    fa_telemetry_cause(b, sizeof(b), 0U);
    TEST_ASSERT_EQUAL_STRING("-", b);
    fa_telemetry_cause(b, sizeof(b), 1U << FA_SENSOR_TEMP);
    TEST_ASSERT_EQUAL_STRING("TEMP", b);
    fa_telemetry_cause(b, sizeof(b), (1U << FA_SENSOR_SMOKE) | (1U << FA_SENSOR_TEMP));
    TEST_ASSERT_EQUAL_STRING("SMOKE+TEMP", b);
}

static void test_status_line_content(void)
{
    fa_alarm_t   ctx;
    fa_reading_t r[FA_SENSOR_COUNT] = {
        [FA_SENSOR_SMOKE] = { .raw = 760U,  .value = 612, .status = FA_SENSOR_OK },
        [FA_SENSOR_TEMP]  = { .raw = 2059U, .value = 248, .status = FA_SENSOR_OK },
    };
    char line[FA_TELEMETRY_LINE_MAX];

    fa_alarm_init(&ctx, NULL);
    fa_alarm_process(&ctx, r);
    const size_t n = fa_telemetry_status(line, sizeof(line), 12U, &ctx);

    TEST_ASSERT_EQUAL_size_t(strlen(line), n);
    TEST_ASSERT_NOT_NULL(strstr(line, "[   12]"));
    TEST_ASSERT_NOT_NULL(strstr(line, "NORMAL"));
    TEST_ASSERT_NOT_NULL(strstr(line, "SMOKE  612 mV"));
    TEST_ASSERT_NOT_NULL(strstr(line, "raw= 760"));
    TEST_ASSERT_NOT_NULL(strstr(line, "24.8 C"));
    TEST_ASSERT_NOT_NULL(strstr(line, "raw=2059"));
    TEST_ASSERT_EQUAL_STRING("\r\n", &line[n - 2U]);
}

static void test_status_line_shows_fault(void)
{
    fa_alarm_t   ctx;
    fa_reading_t r[FA_SENSOR_COUNT] = {
        [FA_SENSOR_SMOKE] = { .raw = 0U,    .value = 0,   .status = FA_SENSOR_OPEN },
        [FA_SENSOR_TEMP]  = { .raw = 2048U, .value = 250, .status = FA_SENSOR_OK },
    };
    char line[FA_TELEMETRY_LINE_MAX];

    fa_alarm_init(&ctx, NULL);
    fa_alarm_process(&ctx, r);
    fa_alarm_process(&ctx, r);
    fa_telemetry_status(line, sizeof(line), 3U, &ctx);

    TEST_ASSERT_NOT_NULL(strstr(line, "FAULT  |"));
    TEST_ASSERT_NOT_NULL(strstr(line, "FAULT"));
}

static void test_counter_display_is_capped(void)
{
    fa_alarm_t   ctx;
    fa_reading_t r[FA_SENSOR_COUNT] = {
        [FA_SENSOR_SMOKE] = { .raw = 3000U, .value = 2500, .status = FA_SENSOR_OK },
        [FA_SENSOR_TEMP]  = { .raw = 2048U, .value = 250,  .status = FA_SENSOR_OK },
    };
    char line[FA_TELEMETRY_LINE_MAX];

    fa_alarm_init(&ctx, NULL);
    for (int i = 0; i < 10; i++)
    {
        fa_alarm_process(&ctx, r);
    }
    fa_telemetry_status(line, sizeof(line), 10U, &ctx);
    TEST_ASSERT_NOT_NULL(strstr(line, "3/3"));
    TEST_ASSERT_NULL(strstr(line, "10/3"));
}

static void test_event_line(void)
{
    char line[64];
    const size_t n = fa_telemetry_event(line, sizeof(line), 7U, "ALARM RAISED");
    TEST_ASSERT_EQUAL_STRING("[    7] >> ALARM RAISED\r\n", line);
    TEST_ASSERT_EQUAL_size_t(strlen(line), n);
}

static void test_small_buffer_is_truncated_safely(void)
{
    char line[10];
    memset(line, 'x', sizeof(line));
    const size_t n = fa_telemetry_event(line, sizeof(line), 7U, "A very long event text");
    TEST_ASSERT_EQUAL_size_t(sizeof(line) - 1U, n);
    TEST_ASSERT_EQUAL_CHAR('\0', line[sizeof(line) - 1U]);
}

static void test_null_buffers_are_rejected(void)
{
    fa_alarm_t ctx;
    fa_alarm_init(&ctx, NULL);
    TEST_ASSERT_EQUAL_size_t(0U, fa_telemetry_status(NULL, 10U, 0U, &ctx));
    TEST_ASSERT_EQUAL_size_t(0U, fa_telemetry_event(NULL, 10U, 0U, "x"));
    TEST_ASSERT_EQUAL_size_t(0U, fa_telemetry_deci(NULL, 10U, 1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_normal_pattern);
    RUN_TEST(test_alarm_led_blinks_2hz);
    RUN_TEST(test_alarm_buzzer_temporal3);
    RUN_TEST(test_alarm_shows_fault_led_if_sensor_faulty);
    RUN_TEST(test_fault_pattern);
    RUN_TEST(test_invalid_state_is_shown_as_fault);
    RUN_TEST(test_deci_formatting);
    RUN_TEST(test_cause_formatting);
    RUN_TEST(test_status_line_content);
    RUN_TEST(test_status_line_shows_fault);
    RUN_TEST(test_counter_display_is_capped);
    RUN_TEST(test_event_line);
    RUN_TEST(test_small_buffer_is_truncated_safely);
    RUN_TEST(test_null_buffers_are_rejected);
    return UNITY_END();
}
