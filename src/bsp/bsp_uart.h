/**
 * @file    bsp_uart.h
 * @brief   USART2 (ST-LINK virtual COM port) for status reporting.
 */
#ifndef BSP_UART_H
#define BSP_UART_H

#include <stddef.h>

/** USART2, 115200 baud, 8N1, no flow control, TX+RX. */
void bsp_uart_init(void);

/**
 * @brief  Transmits a buffer (blocking, bounded by a timeout derived from
 *         the length, so a stuck UART cannot block the control loop).
 */
void bsp_uart_write(const char *data, size_t len);

/** Convenience wrapper for NUL terminated strings. */
void bsp_uart_puts(const char *str);

#endif /* BSP_UART_H */
