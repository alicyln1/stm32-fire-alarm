/**
 * @file    fa_telemetry.c
 * @brief   Formatting of the UART status / event messages.
 */
#include "fa_telemetry.h"

#include <stdio.h>

#include "fa_config.h"

/* The counter keeps running while the alarm is latched; show it capped at
 * the confirmation count ("3/3") to keep the line readable. */
static unsigned shown_count(uint8_t count)
{
    return (count > FA_ALARM_CONFIRM_COUNT) ? (unsigned)FA_ALARM_CONFIRM_COUNT : (unsigned)count;
}

static size_t clamp_written(int n, size_t len)
{
    if (n < 0)
    {
        return 0U;
    }
    /* snprintf returns the length that WOULD have been written. */
    return ((size_t)n < len) ? (size_t)n : (len - 1U);
}

size_t fa_telemetry_deci(char *buf, size_t len, int32_t deci)
{
    if ((buf == NULL) || (len == 0U))
    {
        return 0U;
    }

    const char    *sign = (deci < 0) ? "-" : "";
    const uint32_t mag  = (deci < 0) ? (uint32_t)(-deci) : (uint32_t)deci;

    return clamp_written(snprintf(buf, len, "%s%lu.%lu", sign,
                                  (unsigned long)(mag / 10U), (unsigned long)(mag % 10U)),
                         len);
}

size_t fa_telemetry_cause(char *buf, size_t len, uint8_t cause_mask)
{
    if ((buf == NULL) || (len == 0U))
    {
        return 0U;
    }

    size_t pos = 0U;
    buf[0] = '\0';

    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        if ((cause_mask & (1U << i)) != 0U)
        {
            pos += clamp_written(snprintf(&buf[pos], len - pos, "%s%s", (pos > 0U) ? "+" : "",
                                          fa_sensor_name((fa_sensor_id_t)i)),
                                 len - pos);
        }
    }

    if (pos == 0U)
    {
        pos = clamp_written(snprintf(buf, len, "-"), len);
    }

    return pos;
}

size_t fa_telemetry_status(char *buf, size_t len, uint32_t uptime_s, const fa_alarm_t *ctx)
{
    if ((buf == NULL) || (len == 0U) || (ctx == NULL))
    {
        return 0U;
    }

    const fa_channel_t *smoke = &ctx->ch[FA_SENSOR_SMOKE];
    const fa_channel_t *temp  = &ctx->ch[FA_SENSOR_TEMP];
    char                temp_str[12];

    (void)fa_telemetry_deci(temp_str, sizeof(temp_str), temp->last.value);

    const int n = snprintf(buf, len,
                           "[%5lu] %-6s | SMOKE %4ld mV raw=%4u %-7s %u/%u | TEMP %5s C raw=%4u %-7s %u/%u\r\n",
                           (unsigned long)uptime_s,
                           fa_state_str(ctx->state),
                           (long)smoke->last.value,
                           (unsigned)smoke->last.raw,
                           smoke->faulted ? "FAULT" : fa_sensor_status_str(smoke->last.status),
                           shown_count(smoke->over_count), (unsigned)FA_ALARM_CONFIRM_COUNT,
                           temp_str,
                           (unsigned)temp->last.raw,
                           temp->faulted ? "FAULT" : fa_sensor_status_str(temp->last.status),
                           shown_count(temp->over_count), (unsigned)FA_ALARM_CONFIRM_COUNT);

    return clamp_written(n, len);
}

size_t fa_telemetry_event(char *buf, size_t len, uint32_t uptime_s, const char *text)
{
    if ((buf == NULL) || (len == 0U) || (text == NULL))
    {
        return 0U;
    }

    return clamp_written(snprintf(buf, len, "[%5lu] >> %s\r\n", (unsigned long)uptime_s, text), len);
}
