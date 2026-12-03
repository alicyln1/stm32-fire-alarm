/**
 * @file    main.c
 * @brief   Fire Detection & Alarm Controller - entry point.
 *
 * Target : NUCLEO-C031C6 (STM32C031C6T6, Cortex-M0+, 48 MHz)
 * Library: STM32CubeC0 HAL
 */
#include "main.h"

#include "app/app.h"
#include "bsp/bsp_board.h"
#include "bsp/bsp_clock.h"

int main(void)
{
    /* Reset peripherals, init flash interface and the 1 ms SysTick. */
    if (HAL_Init() != HAL_OK)
    {
        Error_Handler();
    }

    bsp_clock_init();
    app_init();

    for (;;)
    {
        app_poll();
    }
}

void Error_Handler(void)
{
    __disable_irq();

    /* Fail-safe indication: fault LED on, everything else off. Register
     * access is used directly because the HAL state may be corrupted. */
    LED_NORMAL_PORT->BRR = LED_NORMAL_PIN;
    LED_ALARM_PORT->BRR  = LED_ALARM_PIN;
    BUZZER_PORT->BRR     = BUZZER_PIN;
    LED_FAULT_PORT->BSRR = LED_FAULT_PIN;

    for (;;)
    {
        /* Wait here. With FA_CFG_USE_IWDG = 1 the watchdog resets the MCU
         * within ~2 s and the system restarts cleanly. */
    }
}

#ifdef USE_FULL_ASSERT
void assert_failed(uint8_t *file, uint32_t line)
{
    (void)file;
    (void)line;
    Error_Handler();
}
#endif
