/**
 * @file    bsp_timer.c
 * @brief   TIM3 sample time base (1 Hz) and TIM14 buzzer tone generator.
 *
 * TIM3 (APB clock 48 MHz)
 *   PSC = 47999 -> 1 kHz counter clock
 *   ARR =   999 -> update event every 1000 ms
 *
 * TIM14 (only used when FA_CFG_BUZZER_PASSIVE = 1)
 *   PSC =    47 -> 1 MHz counter clock
 *   ARR =   249 -> update event every 250 us (4 kHz)
 *   The ISR toggles the buzzer pin -> 2 kHz square wave.
 *
 * The ISRs only set a flag / toggle a pin; all processing happens in the
 * main loop.
 */
#include "bsp_timer.h"

#include "bsp_board.h"
#include "fa_config.h"
#include "main.h"

#define TICK_TIMER_CLK_HZ     (1000U)
#define TONE_TIMER_CLK_HZ     (1000000U)
#define TONE_IRQ_HZ           (4000U)

static TIM_HandleTypeDef s_htim_tick;
static TIM_HandleTypeDef s_htim_tone;

static volatile uint32_t s_tick_pending;
static uint32_t          s_overruns;

/* ------------------------------------------------------------------------- */
/* MSP                                                                       */
/* ------------------------------------------------------------------------- */
void HAL_TIM_Base_MspInit(TIM_HandleTypeDef *htim)
{
    if (htim->Instance == TIM3)
    {
        __HAL_RCC_TIM3_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM3_IRQn, IRQ_PRIO_TICK_TIMER, 0U);
        HAL_NVIC_EnableIRQ(TIM3_IRQn);
    }
    else if (htim->Instance == TIM14)
    {
        __HAL_RCC_TIM14_CLK_ENABLE();
        HAL_NVIC_SetPriority(TIM14_IRQn, IRQ_PRIO_BUZZER, 0U);
        HAL_NVIC_EnableIRQ(TIM14_IRQn);
    }
    else
    {
        /* not used */
    }
}

/* ------------------------------------------------------------------------- */
/* TIM3 - sample tick                                                        */
/* ------------------------------------------------------------------------- */
void bsp_timer_tick_init(void)
{
    const uint32_t timer_clk = HAL_RCC_GetPCLK1Freq(); /* APB prescaler = 1 */

    s_htim_tick.Instance               = TIM3;
    s_htim_tick.Init.Prescaler         = (timer_clk / TICK_TIMER_CLK_HZ) - 1U;
    s_htim_tick.Init.CounterMode       = TIM_COUNTERMODE_UP;
    s_htim_tick.Init.Period            = ((TICK_TIMER_CLK_HZ * FA_SAMPLE_PERIOD_MS) / 1000U) - 1U;
    s_htim_tick.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    s_htim_tick.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

    if (HAL_TIM_Base_Init(&s_htim_tick) != HAL_OK)
    {
        Error_Handler();
    }

    /* HAL_TIM_Base_Init generates an update event to load PSC, which sets
     * UIF. Clear it so the first tick comes after a full period. */
    __HAL_TIM_CLEAR_FLAG(&s_htim_tick, TIM_FLAG_UPDATE);

    if (HAL_TIM_Base_Start_IT(&s_htim_tick) != HAL_OK)
    {
        Error_Handler();
    }
}

bool bsp_timer_tick_take(void)
{
    bool     ready = false;
    uint32_t pending;

    __disable_irq();
    pending = s_tick_pending;
    s_tick_pending = 0U;
    __enable_irq();

    if (pending > 0U)
    {
        ready = true;
        s_overruns += (pending - 1U);
    }

    return ready;
}

uint32_t bsp_timer_overruns(void)
{
    return s_overruns;
}

void bsp_timer_tick_irq(void)
{
    if (__HAL_TIM_GET_FLAG(&s_htim_tick, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&s_htim_tick, TIM_FLAG_UPDATE);
        s_tick_pending++;
    }
}

/* ------------------------------------------------------------------------- */
/* TIM14 - passive buzzer tone                                               */
/* ------------------------------------------------------------------------- */
void bsp_timer_tone_init(void)
{
    const uint32_t timer_clk = HAL_RCC_GetPCLK1Freq();

    s_htim_tone.Instance               = TIM14;
    s_htim_tone.Init.Prescaler         = (timer_clk / TONE_TIMER_CLK_HZ) - 1U;
    s_htim_tone.Init.CounterMode       = TIM_COUNTERMODE_UP;
    s_htim_tone.Init.Period            = (TONE_TIMER_CLK_HZ / TONE_IRQ_HZ) - 1U;
    s_htim_tone.Init.ClockDivision     = TIM_CLOCKDIVISION_DIV1;
    s_htim_tone.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_ENABLE;

    if (HAL_TIM_Base_Init(&s_htim_tone) != HAL_OK)
    {
        Error_Handler();
    }
    __HAL_TIM_CLEAR_FLAG(&s_htim_tone, TIM_FLAG_UPDATE);
}

void bsp_timer_tone_enable(bool on)
{
    static bool s_running = false;

    if (on == s_running)
    {
        return;
    }

    if (on)
    {
        __HAL_TIM_SET_COUNTER(&s_htim_tone, 0U);
        (void)HAL_TIM_Base_Start_IT(&s_htim_tone);
    }
    else
    {
        (void)HAL_TIM_Base_Stop_IT(&s_htim_tone);
        HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, GPIO_PIN_RESET);
    }
    s_running = on;
}

void bsp_timer_tone_irq(void)
{
    if (__HAL_TIM_GET_FLAG(&s_htim_tone, TIM_FLAG_UPDATE) != RESET)
    {
        __HAL_TIM_CLEAR_FLAG(&s_htim_tone, TIM_FLAG_UPDATE);
        HAL_GPIO_TogglePin(BUZZER_PORT, BUZZER_PIN);
    }
}
