/**
 * @file    bsp_iwdg.c
 * @brief   Independent watchdog.
 *
 * Timeout = 64 * 1000 / 32 kHz = 2.0 s. The main loop refreshes it on
 * every iteration; the 1 Hz processing step plus UART output takes far
 * less than that, so only a real lock-up triggers a reset.
 */
#include "bsp_iwdg.h"

#include "bsp_board.h"
#include "main.h"

#if (FA_CFG_USE_IWDG == 1)
static IWDG_HandleTypeDef s_hiwdg;
#endif

static bool s_reset_by_iwdg;

void bsp_iwdg_init(void)
{
    /* Latch and clear the reset cause before anything else. */
    s_reset_by_iwdg = (__HAL_RCC_GET_FLAG(RCC_FLAG_IWDGRST) != 0U);
    __HAL_RCC_CLEAR_RESET_FLAGS();

#if (FA_CFG_USE_IWDG == 1)
    s_hiwdg.Instance       = IWDG;
    s_hiwdg.Init.Prescaler = IWDG_PRESCALER_64;
    s_hiwdg.Init.Window    = IWDG_WINDOW_DISABLE;
    s_hiwdg.Init.Reload    = 1000U;
    if (HAL_IWDG_Init(&s_hiwdg) != HAL_OK)
    {
        Error_Handler();
    }
#endif
}

void bsp_iwdg_refresh(void)
{
#if (FA_CFG_USE_IWDG == 1)
    (void)HAL_IWDG_Refresh(&s_hiwdg);
#endif
}

bool bsp_iwdg_caused_reset(void)
{
    return s_reset_by_iwdg;
}
