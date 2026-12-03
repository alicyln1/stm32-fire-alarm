/**
 * @file    test_sensor.c
 * @brief   Unit tests: ADC conversion, NTC table and plausibility checks.
 */
#include <unity.h>

#include "fa_config.h"
#include "fa_sensor.h"

void setUp(void) {}
void tearDown(void) {}

/* ------------------------------------------------------------------------- */
/* ADC -> mV                                                                 */
/* ------------------------------------------------------------------------- */
static void test_adc_to_mv_limits(void)
{
    TEST_ASSERT_EQUAL_INT32(0, fa_adc_to_mv(0U));
    TEST_ASSERT_EQUAL_INT32(FA_ADC_VREF_MV, fa_adc_to_mv(FA_ADC_MAX_COUNT));
    TEST_ASSERT_EQUAL_INT32(1650, fa_adc_to_mv(2048U));
}

static void test_adc_to_mv_clamps_out_of_range_input(void)
{
    TEST_ASSERT_EQUAL_INT32(FA_ADC_VREF_MV, fa_adc_to_mv(0xFFFFU));
}

/* ------------------------------------------------------------------------- */
/* NTC                                                                       */
/* ------------------------------------------------------------------------- */
static void test_ntc_nominal_point_25c(void)
{
    /* 10k NTC == 10k series resistor -> exactly half scale at 25 C */
    TEST_ASSERT_EQUAL_INT32(250, fa_ntc_adc_to_deci_celsius(2048U));
}

static void test_ntc_table_points(void)
{
    TEST_ASSERT_EQUAL_INT32(0,    fa_ntc_adc_to_deci_celsius(3156U));
    TEST_ASSERT_EQUAL_INT32(600,  fa_ntc_adc_to_deci_celsius(815U));
    TEST_ASSERT_EQUAL_INT32(1000, fa_ntc_adc_to_deci_celsius(267U));
}

static void test_ntc_interpolation_between_points(void)
{
    /* Halfway between 55 C (940) and 60 C (815) */
    const int32_t t = fa_ntc_adc_to_deci_celsius((940U + 815U) / 2U);
    TEST_ASSERT_INT32_WITHIN(3, 575, t);
}

static void test_ntc_clamps_to_table_range(void)
{
    TEST_ASSERT_EQUAL_INT32(-400, fa_ntc_adc_to_deci_celsius(4095U));
    TEST_ASSERT_EQUAL_INT32(1250, fa_ntc_adc_to_deci_celsius(0U));
}

static void test_ntc_is_monotonic(void)
{
    int32_t prev = fa_ntc_adc_to_deci_celsius(0U);
    for (uint32_t raw = 1U; raw <= FA_ADC_MAX_COUNT; raw++)
    {
        const int32_t t = fa_ntc_adc_to_deci_celsius((uint16_t)raw);
        TEST_ASSERT_TRUE_MESSAGE(t <= prev, "temperature must not rise with ADC count");
        prev = t;
    }
}

static void test_ntc_inverse_round_trip(void)
{
    for (int32_t dc = -400; dc <= 1250; dc += 7)
    {
        const uint16_t raw = fa_ntc_deci_celsius_to_adc(dc);
        TEST_ASSERT_INT32_WITHIN(3, dc, fa_ntc_adc_to_deci_celsius(raw));
    }
}

/* ------------------------------------------------------------------------- */
/* Smoke plausibility                                                        */
/* ------------------------------------------------------------------------- */
static void test_smoke_normal_value_is_ok(void)
{
    const fa_reading_t r = fa_smoke_evaluate(1000U, true);
    TEST_ASSERT_EQUAL(FA_SENSOR_OK, r.status);
    TEST_ASSERT_EQUAL_UINT16(1000U, r.raw);
    TEST_ASSERT_EQUAL_INT32(fa_adc_to_mv(1000U), r.value);
}

static void test_smoke_near_zero_is_open_circuit(void)
{
    TEST_ASSERT_EQUAL(FA_SENSOR_OPEN, fa_smoke_evaluate(0U, true).status);
    TEST_ASSERT_EQUAL(FA_SENSOR_OPEN, fa_smoke_evaluate(30U, true).status); /* ~24 mV */
}

static void test_smoke_saturated_is_not_a_fault(void)
{
    /* Very dense smoke can drive the input to the rail: must stay usable. */
    TEST_ASSERT_EQUAL(FA_SENSOR_OK, fa_smoke_evaluate(FA_ADC_MAX_COUNT, true).status);
}

static void test_smoke_adc_error(void)
{
    TEST_ASSERT_EQUAL(FA_SENSOR_ADC_ERROR, fa_smoke_evaluate(1000U, false).status);
}

/* ------------------------------------------------------------------------- */
/* Temperature plausibility                                                  */
/* ------------------------------------------------------------------------- */
static void test_temp_room_is_ok(void)
{
    const fa_reading_t r = fa_temp_evaluate(2048U, true);
    TEST_ASSERT_EQUAL(FA_SENSOR_OK, r.status);
    TEST_ASSERT_EQUAL_INT32(250, r.value);
}

static void test_temp_open_circuit(void)
{
    TEST_ASSERT_EQUAL(FA_SENSOR_OPEN, fa_temp_evaluate(4095U, true).status);
    TEST_ASSERT_EQUAL(FA_SENSOR_OPEN, fa_temp_evaluate(FA_TEMP_OPEN_COUNT + 1U, true).status);
    TEST_ASSERT_EQUAL(FA_SENSOR_OK, fa_temp_evaluate(FA_TEMP_OPEN_COUNT, true).status);
}

static void test_temp_short_circuit(void)
{
    TEST_ASSERT_EQUAL(FA_SENSOR_SHORT, fa_temp_evaluate(0U, true).status);
    TEST_ASSERT_EQUAL(FA_SENSOR_SHORT, fa_temp_evaluate(FA_TEMP_SHORT_COUNT - 1U, true).status);
    TEST_ASSERT_EQUAL(FA_SENSOR_OK, fa_temp_evaluate(FA_TEMP_SHORT_COUNT, true).status);
}

static void test_temp_adc_error(void)
{
    TEST_ASSERT_EQUAL(FA_SENSOR_ADC_ERROR, fa_temp_evaluate(2048U, false).status);
}

static void test_names(void)
{
    TEST_ASSERT_EQUAL_STRING("SMOKE", fa_sensor_name(FA_SENSOR_SMOKE));
    TEST_ASSERT_EQUAL_STRING("TEMP", fa_sensor_name(FA_SENSOR_TEMP));
    TEST_ASSERT_EQUAL_STRING("OPEN", fa_sensor_status_str(FA_SENSOR_OPEN));
    TEST_ASSERT_EQUAL_STRING("SHORT", fa_sensor_status_str(FA_SENSOR_SHORT));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_adc_to_mv_limits);
    RUN_TEST(test_adc_to_mv_clamps_out_of_range_input);
    RUN_TEST(test_ntc_nominal_point_25c);
    RUN_TEST(test_ntc_table_points);
    RUN_TEST(test_ntc_interpolation_between_points);
    RUN_TEST(test_ntc_clamps_to_table_range);
    RUN_TEST(test_ntc_is_monotonic);
    RUN_TEST(test_ntc_inverse_round_trip);
    RUN_TEST(test_smoke_normal_value_is_ok);
    RUN_TEST(test_smoke_near_zero_is_open_circuit);
    RUN_TEST(test_smoke_saturated_is_not_a_fault);
    RUN_TEST(test_smoke_adc_error);
    RUN_TEST(test_temp_room_is_ok);
    RUN_TEST(test_temp_open_circuit);
    RUN_TEST(test_temp_short_circuit);
    RUN_TEST(test_temp_adc_error);
    RUN_TEST(test_names);
    return UNITY_END();
}
