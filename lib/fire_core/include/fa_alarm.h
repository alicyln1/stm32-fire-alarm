/**
 * @file    fa_alarm.h
 * @brief   Fire alarm decision logic (state machine).
 *
 * States
 * ------
 *   NORMAL : all sensors valid, no confirmed alarm
 *   FAULT  : at least one sensor is faulty and no alarm is latched
 *   ALARM  : a threshold was exceeded on FA_ALARM_CONFIRM_COUNT consecutive
 *            samples. ALARM is latched: it is only left through a reset
 *            request, and only if no alarm condition is still present.
 *
 * Priority: ALARM > FAULT > NORMAL (a fire must never be masked by a fault
 * on another sensor).
 *
 * The module is pure C without any hardware dependency.
 */
#ifndef FA_ALARM_H
#define FA_ALARM_H

#include <stdbool.h>
#include <stdint.h>

#include "fa_sensor.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    FA_STATE_NORMAL = 0,
    FA_STATE_ALARM,
    FA_STATE_FAULT
} fa_state_t;

/** Result of a reset request. */
typedef enum
{
    FA_RESET_ACCEPTED = 0,       /**< Alarm cleared                          */
    FA_RESET_REJECTED_ACTIVE,    /**< Alarm condition still present          */
    FA_RESET_NOT_IN_ALARM        /**< Nothing to reset                       */
} fa_reset_result_t;

/** Event flags returned by fa_alarm_process(). */
#define FA_EVT_NONE            (0x00U)
#define FA_EVT_STATE_CHANGED   (0x01U)
#define FA_EVT_ALARM_RAISED    (0x02U)
#define FA_EVT_FAULT_RAISED    (0x04U)  /**< A sensor entered fault           */
#define FA_EVT_FAULT_CLEARED   (0x08U)  /**< A sensor recovered from fault    */

/** Alarm / clear levels of one channel (same unit as fa_reading_t.value). */
typedef struct
{
    int32_t alarm_level;   /**< value >= alarm_level  -> exceeded           */
    int32_t clear_level;   /**< value <  clear_level  -> condition gone     */
} fa_threshold_t;

/** Run-time data of one sensor channel. */
typedef struct
{
    fa_reading_t last;          /**< Most recent sample                     */
    uint8_t      over_count;    /**< Consecutive samples >= alarm level     */
    uint8_t      invalid_count; /**< Consecutive invalid samples            */
    uint8_t      valid_count;   /**< Consecutive valid samples              */
    bool         faulted;       /**< Confirmed sensor fault                 */
} fa_channel_t;

/** Alarm controller context. */
typedef struct
{
    fa_state_t     state;
    bool           alarm_latched;
    uint8_t        alarm_cause;                  /**< Bit n = fa_sensor_id_t n */
    fa_channel_t   ch[FA_SENSOR_COUNT];
    fa_threshold_t thr[FA_SENSOR_COUNT];
} fa_alarm_t;

/**
 * @brief  Initializes the controller with the given thresholds.
 * @param  thr  Array of FA_SENSOR_COUNT thresholds, or NULL to use the
 *              defaults from fa_config.h.
 */
void fa_alarm_init(fa_alarm_t *ctx, const fa_threshold_t *thr);

/**
 * @brief  Feeds one new sample set (called once per sample period).
 * @param  readings  Array of FA_SENSOR_COUNT readings, indexed by
 *                   fa_sensor_id_t.
 * @return Bitwise OR of FA_EVT_* flags.
 */
uint32_t fa_alarm_process(fa_alarm_t *ctx, const fa_reading_t *readings);

/**
 * @brief  Handles an operator reset request (push button).
 *
 * The alarm is cleared only if, for every non-faulty sensor, the latest
 * value is below its clear level. Otherwise the system stays in ALARM.
 */
fa_reset_result_t fa_alarm_request_reset(fa_alarm_t *ctx);

fa_state_t fa_alarm_state(const fa_alarm_t *ctx);

/** true if the channel currently has a confirmed fault. */
bool fa_alarm_channel_faulted(const fa_alarm_t *ctx, fa_sensor_id_t id);

const char *fa_state_str(fa_state_t state);
const char *fa_reset_result_str(fa_reset_result_t res);

#ifdef __cplusplus
}
#endif

#endif /* FA_ALARM_H */
