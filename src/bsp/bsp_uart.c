/**
 * @file    bsp_uart.c
 * @brief   USART2 (ST-LINK virtual COM port) for status reporting.
 *
 * A status line is ~110 characters -> ~10 ms at 115200 baud, once per
 * second. Blocking transmission is therefore acceptable and keeps the
 * output ordering trivial; the timeout guarantees the loop keeps running.
 */
#include "bsp_uart.h"

#include <string.h>

#include "bsp_board.h"
#include "main.h"

/* 10 bits per character at 115200 baud ~ 87 us -> ~1 ms per 11 chars.
 * Allow 2x the nominal time plus a fixed margin. */
#define UART_TIMEOUT_MS(len)   ((((uint32_t)(len) * 2U) / 10U) + 20U)

static UART_HandleTypeDef s_huart;

void HAL_UART_MspInit(UART_HandleTypeDef *huart)
{
    GPIO_InitTypeDef gpio = { 0 };

    if (huart->Instance != USART2)
    {
        return;
    }

    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    gpio.Pin       = UART_TX_PIN | UART_RX_PIN;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;  /* idle high on RX if VCP is unplugged */
    gpio.Speed     = GPIO_SPEED_FREQ_LOW;
    gpio.Alternate = UART_AF;
    HAL_GPIO_Init(UART_TX_PORT, &gpio);
}

void bsp_uart_init(void)
{
    s_huart.Instance                    = USART2;
    s_huart.Init.BaudRate               = UART_BAUDRATE;
    s_huart.Init.WordLength             = UART_WORDLENGTH_8B;
    s_huart.Init.StopBits               = UART_STOPBITS_1;
    s_huart.Init.Parity                 = UART_PARITY_NONE;
    s_huart.Init.Mode                   = UART_MODE_TX_RX;
    s_huart.Init.HwFlowCtl              = UART_HWCONTROL_NONE;
    s_huart.Init.OverSampling           = UART_OVERSAMPLING_16;
    s_huart.Init.OneBitSampling         = UART_ONE_BIT_SAMPLE_DISABLE;
    s_huart.Init.ClockPrescaler         = UART_PRESCALER_DIV1;
    s_huart.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;

    if (HAL_UART_Init(&s_huart) != HAL_OK)
    {
        Error_Handler();
    }
}

void bsp_uart_write(const char *data, size_t len)
{
    if ((data == NULL) || (len == 0U))
    {
        return;
    }
    (void)HAL_UART_Transmit(&s_huart, (const uint8_t *)data, (uint16_t)len, UART_TIMEOUT_MS(len));
}

void bsp_uart_puts(const char *str)
{
    if (str != NULL)
    {
        bsp_uart_write(str, strlen(str));
    }
}
