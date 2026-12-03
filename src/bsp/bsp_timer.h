/**
 * @file    bsp_timer.h
 * @brief   TIM3 sample time base (1 Hz) and TIM14 buzzer tone generator.
 */
#ifndef BSP_TIMER_H
#define BSP_TIMER_H

#include <stdbool.h>
#include <stdint.h>

/** Configures and starts TIM3 with a 1 Hz update interrupt. */
void bsp_timer_tick_init(void);

/**
 * @brief  Returns true once per elapsed sample period (consumes the flag).
 *
 * If the main loop missed periods (should never happen), the number of
 * missed ticks is accumulated in bsp_timer_overruns().
 */
bool bsp_timer_tick_take(void);

/** Number of sample ticks that were not consumed in time (diagnostics). */
uint32_t bsp_timer_overruns(void);

/** Configures TIM14 (4 kHz update IRQ) used to drive a passive buzzer. */
void bsp_timer_tone_init(void);

/** Starts / stops the 2 kHz square wave on the buzzer pin. */
void bsp_timer_tone_enable(bool on);

/** Called from the IRQ handlers in stm32c0xx_it.c. */
void bsp_timer_tick_irq(void);
void bsp_timer_tone_irq(void);

#endif /* BSP_TIMER_H */
