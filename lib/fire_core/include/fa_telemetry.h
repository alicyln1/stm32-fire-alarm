/**
 * @file    fa_telemetry.h
 * @brief   Formatting of the UART status / event messages.
 *
 * Output format (one line per sample period, 115200 8N1):
 *
 *   [   12] NORMAL | SMOKE  612 mV raw= 760 OK    0/3 | TEMP  24.8 C raw=2059 OK    0/3
 *
 * Events are printed on their own line prefixed with '>>':
 *
 *   [   15] >> ALARM RAISED (cause: TEMP)
 *
 * Only integer arithmetic is used, so no float support is needed in printf.
 */
#ifndef FA_TELEMETRY_H
#define FA_TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "fa_alarm.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Recommended buffer size for one line. */
#define FA_TELEMETRY_LINE_MAX   (160U)

/**
 * @brief  Formats the periodic status line (terminated with "\r\n").
 * @return Number of characters written (excluding '\0'), 0 on error.
 */
size_t fa_telemetry_status(char *buf, size_t len, uint32_t uptime_s, const fa_alarm_t *ctx);

/**
 * @brief  Formats an event line: "[uptime] >> text\r\n".
 */
size_t fa_telemetry_event(char *buf, size_t len, uint32_t uptime_s, const char *text);

/**
 * @brief  Writes the names of the sensors in a cause bitmask, e.g. "SMOKE+TEMP".
 */
size_t fa_telemetry_cause(char *buf, size_t len, uint8_t cause_mask);

/** Formats a temperature in 0.1 C as "-12.3". */
size_t fa_telemetry_deci(char *buf, size_t len, int32_t deci);

#ifdef __cplusplus
}
#endif

#endif /* FA_TELEMETRY_H */
