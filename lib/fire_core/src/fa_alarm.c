/**
 * @file    fa_alarm.c
 * @brief   Fire alarm decision logic (state machine).
 */
#include "fa_alarm.h"

#include <stddef.h>
#include <string.h>

#include "fa_config.h"

static const fa_threshold_t k_default_thr[FA_SENSOR_COUNT] = {
    [FA_SENSOR_SMOKE] = { .alarm_level = FA_SMOKE_ALARM_MV, .clear_level = FA_SMOKE_CLEAR_MV },
    [FA_SENSOR_TEMP]  = { .alarm_level = FA_TEMP_ALARM_DC,  .clear_level = FA_TEMP_CLEAR_DC  },
};

static uint8_t sat_inc(uint8_t v)
{
    return (v < UINT8_MAX) ? (uint8_t)(v + 1U) : v;
}

/** Updates the fault filter of one channel, returns FA_EVT_FAULT_* flags. */
static uint32_t update_fault_filter(fa_channel_t *ch)
{
    uint32_t evt = FA_EVT_NONE;

    if (ch->last.status != FA_SENSOR_OK)
    {
        ch->valid_count   = 0U;
        ch->invalid_count = sat_inc(ch->invalid_count);

        if ((!ch->faulted) && (ch->invalid_count >= FA_FAULT_CONFIRM_COUNT))
        {
            ch->faulted = true;
            evt |= FA_EVT_FAULT_RAISED;
        }
    }
    else
    {
        ch->invalid_count = 0U;
        ch->valid_count   = sat_inc(ch->valid_count);

        if (ch->faulted && (ch->valid_count >= FA_FAULT_RECOVER_COUNT))
        {
            ch->faulted = false;
            evt |= FA_EVT_FAULT_CLEARED;
        }
    }

    return evt;
}

/** Updates the "consecutive exceed" counter of one channel. */
static void update_over_counter(fa_channel_t *ch, const fa_threshold_t *thr)
{
    /* Only a valid sample can count towards an alarm. An invalid sample
     * breaks the "consecutive" sequence. */
    if ((ch->last.status == FA_SENSOR_OK) && (ch->last.value >= thr->alarm_level))
    {
        ch->over_count = sat_inc(ch->over_count);
    }
    else
    {
        ch->over_count = 0U;
    }
}

static bool any_fault(const fa_alarm_t *ctx)
{
    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        if (ctx->ch[i].faulted)
        {
            return true;
        }
    }
    return false;
}

static fa_state_t resolve_state(const fa_alarm_t *ctx)
{
    if (ctx->alarm_latched)
    {
        return FA_STATE_ALARM;
    }
    if (any_fault(ctx))
    {
        return FA_STATE_FAULT;
    }
    return FA_STATE_NORMAL;
}

void fa_alarm_init(fa_alarm_t *ctx, const fa_threshold_t *thr)
{
    if (ctx == NULL)
    {
        return;
    }

    (void)memset(ctx, 0, sizeof(*ctx));
    (void)memcpy(ctx->thr, (thr != NULL) ? thr : k_default_thr, sizeof(ctx->thr));
    ctx->state = FA_STATE_NORMAL;
}

uint32_t fa_alarm_process(fa_alarm_t *ctx, const fa_reading_t *readings)
{
    uint32_t evt = FA_EVT_NONE;

    if ((ctx == NULL) || (readings == NULL))
    {
        return evt;
    }

    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        fa_channel_t *ch = &ctx->ch[i];

        ch->last = readings[i];
        evt |= update_fault_filter(ch);
        update_over_counter(ch, &ctx->thr[i]);

        if (ch->over_count >= FA_ALARM_CONFIRM_COUNT)
        {
            if (!ctx->alarm_latched)
            {
                ctx->alarm_latched = true;
                evt |= FA_EVT_ALARM_RAISED;
            }
            ctx->alarm_cause |= (uint8_t)(1U << i);
        }
    }

    const fa_state_t new_state = resolve_state(ctx);
    if (new_state != ctx->state)
    {
        ctx->state = new_state;
        evt |= FA_EVT_STATE_CHANGED;
    }

    return evt;
}

fa_reset_result_t fa_alarm_request_reset(fa_alarm_t *ctx)
{
    if ((ctx == NULL) || (!ctx->alarm_latched))
    {
        return FA_RESET_NOT_IN_ALARM;
    }

    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        const fa_channel_t *ch = &ctx->ch[i];

        /* A faulty sensor cannot prove that the condition is gone; its
         * value is ignored and the fault itself is reported via FAULT. */
        if ((!ch->faulted) && (ch->last.status == FA_SENSOR_OK) &&
            (ch->last.value >= ctx->thr[i].clear_level))
        {
            return FA_RESET_REJECTED_ACTIVE;
        }
    }

    ctx->alarm_latched = false;
    ctx->alarm_cause   = 0U;
    for (uint32_t i = 0U; i < (uint32_t)FA_SENSOR_COUNT; i++)
    {
        ctx->ch[i].over_count = 0U;
    }
    ctx->state = resolve_state(ctx);

    return FA_RESET_ACCEPTED;
}

fa_state_t fa_alarm_state(const fa_alarm_t *ctx)
{
    return (ctx != NULL) ? ctx->state : FA_STATE_FAULT;
}

bool fa_alarm_channel_faulted(const fa_alarm_t *ctx, fa_sensor_id_t id)
{
    if ((ctx == NULL) || ((uint32_t)id >= (uint32_t)FA_SENSOR_COUNT))
    {
        return true;
    }
    return ctx->ch[id].faulted;
}

const char *fa_state_str(fa_state_t state)
{
    switch (state)
    {
        case FA_STATE_NORMAL: return "NORMAL";
        case FA_STATE_ALARM:  return "ALARM";
        case FA_STATE_FAULT:  return "FAULT";
        default:              return "?";
    }
}

const char *fa_reset_result_str(fa_reset_result_t res)
{
    switch (res)
    {
        case FA_RESET_ACCEPTED:        return "ACCEPTED";
        case FA_RESET_REJECTED_ACTIVE: return "REJECTED (condition still active)";
        case FA_RESET_NOT_IN_ALARM:    return "IGNORED (not in alarm)";
        default:                       return "?";
    }
}
