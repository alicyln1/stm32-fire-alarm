/**
 * @file    app.c
 * @brief   Fire alarm application.
 *
 * Execution model: bare-metal super loop + interrupts.
 *
 *   TIM3 IRQ (1 Hz) ----> tick flag ----+
 *   EXTI8 IRQ (button) -> edge flag ----+--> app_poll() (main loop)
 *   SysTick (1 kHz) ----> HAL tick -----+       |
 *                                               +-- on tick  : read sensors, run state
 *                                               |              machine, report on UART
 *                                               +-- on press : reset request
 *                                               +-- always   : refresh LED/buzzer
 *                                                              pattern, kick watchdog
 *
 * Between events the core sleeps with WFI (woken by SysTick at least
 * every 1 ms).
 */
#include "app.h"

#include <stdio.h>

#include "bsp/bsp_board.h"
#include "bsp/bsp_gpio.h"
#include "bsp/bsp_iwdg.h"
#include "bsp/bsp_timer.h"
#include "bsp/bsp_uart.h"
#include "fa_alarm.h"
#include "fa_config.h"
#include "fa_indicator.h"
#include "fa_telemetry.h"
#include "sensor_source.h"

#ifndef FW_VERSION
#define FW_VERSION "dev"
#endif

static fa_alarm_t s_alarm;
static uint32_t   s_sample_index;      /* number of processed samples        */
static uint32_t   s_state_entry_ms;    /* HAL tick when the state was entered */
static fa_state_t s_shown_state;       /* state the outputs were last set for */
static bool       s_prev_fault[FA_SENSOR_COUNT]; /* last reported fault flags */
static char       s_line[FA_TELEMETRY_LINE_MAX];  /* complete UART line        */
static char       s_evt[96];                     /* event text (before framing) */

/* ------------------------------------------------------------------------- */
/* Reporting helpers                                                         */
/* ------------------------------------------------------------------------- */
static uint32_t uptime_s(void)
{
    return s_sample_index;
}

static void report_event(const char *text)
{
    const size_t n = fa_telemetry_event(s_line, sizeof(s_line), uptime_s(), text);
    bsp_uart_write(s_line, n);
}

static void report_status(void)
{
    const size_t n = fa_telemetry_status(s_line, sizeof(s_line), uptime_s(), &s_alarm);
    bsp_uart_write(s_line, n);
}

static void report_banner(void)
{
    char t_alarm[12];
    char t_clear[12];

    (void)fa_telemetry_deci(t_alarm, sizeof(t_alarm), FA_TEMP_ALARM_DC);
    (void)fa_telemetry_deci(t_clear, sizeof(t_clear), FA_TEMP_CLEAR_DC);

    bsp_uart_puts("\r\n========================================================\r\n");
    bsp_uart_puts(" Fire Detection & Alarm Controller  fw " FW_VERSION "\r\n");
    bsp_uart_puts(" MCU: STM32C031C6 @ 48 MHz\r\n");
    bsp_uart_puts("========================================================\r\n");

    (void)snprintf(s_line, sizeof(s_line), " Sensor source : %s\r\n", sensor_source_name());
    bsp_uart_puts(s_line);
    (void)snprintf(s_line, sizeof(s_line), " Smoke  alarm  : >= %d mV (reset < %d mV, open < %d mV)\r\n",
                   FA_SMOKE_ALARM_MV, FA_SMOKE_CLEAR_MV, FA_SMOKE_OPEN_MV);
    bsp_uart_puts(s_line);
    (void)snprintf(s_line, sizeof(s_line), " Temp   alarm  : >= %s C (reset < %s C)\r\n", t_alarm, t_clear);
    bsp_uart_puts(s_line);
    (void)snprintf(s_line, sizeof(s_line), " Confirmation  : %u consecutive samples, period %u ms\r\n",
                   (unsigned)FA_ALARM_CONFIRM_COUNT, (unsigned)FA_SAMPLE_PERIOD_MS);
    bsp_uart_puts(s_line);
    (void)snprintf(s_line, sizeof(s_line), " Watchdog      : %s%s\r\n",
                   (FA_CFG_USE_IWDG == 1) ? "enabled" : "disabled",
                   bsp_iwdg_caused_reset() ? "  (!) last reset was caused by IWDG" : "");
    bsp_uart_puts(s_line);
    bsp_uart_puts("--------------------------------------------------------\r\n");
}

static void report_events(uint32_t evt)
{
    char cause[24];

    if ((evt & FA_EVT_ALARM_RAISED) != 0U)
    {
        (void)fa_telemetry_cause(cause, sizeof(cause), s_alarm.alarm_cause);
        (void)snprintf(s_evt, sizeof(s_evt), "ALARM RAISED (cause: %s)", cause);
        report_event(s_evt);
    }

    /* The core signals FAULT_RAISED / FAULT_CLEARED globally; find out which
     * channel changed by comparing with the previously reported flags. */
    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        const bool faulted = fa_alarm_channel_faulted(&s_alarm, (fa_sensor_id_t)i);

        if (faulted != s_prev_fault[i])
        {
            (void)snprintf(s_evt, sizeof(s_evt), "SENSOR %s %s (%s)",
                           fa_sensor_name((fa_sensor_id_t)i),
                           faulted ? "FAULT" : "RECOVERED",
                           fa_sensor_status_str(s_alarm.ch[i].last.status));
            report_event(s_evt);
            s_prev_fault[i] = faulted;
        }
    }

    if ((evt & FA_EVT_STATE_CHANGED) != 0U)
    {
        (void)snprintf(s_evt, sizeof(s_evt), "STATE -> %s", fa_state_str(fa_alarm_state(&s_alarm)));
        report_event(s_evt);
    }
}

/* ------------------------------------------------------------------------- */
/* Outputs                                                                   */
/* ------------------------------------------------------------------------- */
static bool any_sensor_fault(void)
{
    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        if (fa_alarm_channel_faulted(&s_alarm, (fa_sensor_id_t)i))
        {
            return true;
        }
    }
    return false;
}

static void update_outputs(void)
{
    const uint32_t   now   = HAL_GetTick();
    const fa_state_t state = fa_alarm_state(&s_alarm);

    if (state != s_shown_state)
    {
        s_shown_state    = state;
        s_state_entry_ms = now; /* restart the pattern at its "on" phase */
    }

    const fa_outputs_t out = fa_indicator_compute(state, any_sensor_fault(), now - s_state_entry_ms);

    bsp_led_set(BSP_LED_NORMAL, out.led_normal);
    bsp_led_set(BSP_LED_ALARM, out.led_alarm);
    bsp_led_set(BSP_LED_FAULT, out.led_fault);
    bsp_buzzer_set(out.buzzer);
}

/* ------------------------------------------------------------------------- */
/* Main loop steps                                                           */
/* ------------------------------------------------------------------------- */
static void process_sample(void)
{
    fa_reading_t readings[FA_SENSOR_COUNT];

    s_sample_index++;
    bsp_led_toggle(BSP_LED_HEARTBEAT);

    sensor_source_read(s_sample_index, readings);
    const uint32_t evt = fa_alarm_process(&s_alarm, readings);

    report_status();
    report_events(evt);
}

static void process_button(void)
{
    const fa_state_t        before = fa_alarm_state(&s_alarm);
    const fa_reset_result_t res    = fa_alarm_request_reset(&s_alarm);

    (void)snprintf(s_evt, sizeof(s_evt), "RESET BUTTON: %s", fa_reset_result_str(res));
    report_event(s_evt);

    if (fa_alarm_state(&s_alarm) != before)
    {
        (void)snprintf(s_evt, sizeof(s_evt), "STATE -> %s", fa_state_str(fa_alarm_state(&s_alarm)));
        report_event(s_evt);
    }
}

void app_init(void)
{
    bsp_iwdg_init();
    bsp_gpio_init();
    bsp_uart_init();
    sensor_source_init();
    fa_alarm_init(&s_alarm, NULL);

    s_shown_state    = fa_alarm_state(&s_alarm);
    s_state_entry_ms = HAL_GetTick();
    update_outputs();

    report_banner();

    /* Start sampling last, so the first tick finds everything ready. */
    bsp_timer_tick_init();
}

void app_poll(void)
{
    if (bsp_timer_tick_take())
    {
        process_sample();
    }

    if (bsp_button_take_press())
    {
        process_button();
    }

    update_outputs();
    bsp_iwdg_refresh();

#if (FA_CFG_USE_WFI == 1)
    /* Sleep until the next interrupt (SysTick wakes us every 1 ms). */
    __WFI();
#endif
}
