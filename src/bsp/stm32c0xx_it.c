/**
 * @file    stm32c0xx_it.c
 * @brief   Interrupt service routines.
 *
 * Every handler is kept minimal: it acknowledges the hardware flag and
 * hands over to the main loop via a flag or a counter.
 */
#include "bsp_board.h"
#include "bsp_gpio.h"
#include "bsp_timer.h"
#include "main.h"

/* ------------------------------------------------------------------------- */
/* Cortex-M0+ exceptions                                                     */
/* ------------------------------------------------------------------------- */
void NMI_Handler(void)
{
    Error_Handler();
}

void HardFault_Handler(void)
{
    Error_Handler();
}

void SVC_Handler(void)
{
}

void PendSV_Handler(void)
{
}

void SysTick_Handler(void)
{
    HAL_IncTick();
}

/* ------------------------------------------------------------------------- */
/* Peripheral interrupts                                                     */
/* ------------------------------------------------------------------------- */
void TIM3_IRQHandler(void)
{
    bsp_timer_tick_irq();
}

void TIM14_IRQHandler(void)
{
    bsp_timer_tone_irq();
}

void EXTI4_15_IRQHandler(void)
{
    bsp_button_irq();
}
