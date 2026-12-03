/**
 * @file    bsp_clock.h
 * @brief   System clock configuration.
 */
#ifndef BSP_CLOCK_H
#define BSP_CLOCK_H

/**
 * @brief  SYSCLK = HSI48 / 1 = 48 MHz, AHB = APB = 48 MHz, 1 flash wait state.
 */
void bsp_clock_init(void);

#endif /* BSP_CLOCK_H */
