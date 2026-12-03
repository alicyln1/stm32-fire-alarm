/**
 * @file    bsp_gpio.h
 * @brief   Discrete I/O: status LEDs, buzzer and the alarm reset button.
 */
#ifndef BSP_GPIO_H
#define BSP_GPIO_H

#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    BSP_LED_NORMAL = 0,   /**< Green  */
    BSP_LED_ALARM,        /**< Red    */
    BSP_LED_FAULT,        /**< Yellow */
    BSP_LED_HEARTBEAT,    /**< On-board LD4 */
    BSP_LED_COUNT
} bsp_led_t;

/** Configures all outputs (driven low = off) and the button EXTI line. */
void bsp_gpio_init(void);

void bsp_led_set(bsp_led_t led, bool on);
void bsp_led_toggle(bsp_led_t led);

/** Switches the buzzer on/off (static level or 2 kHz tone, see board.h). */
void bsp_buzzer_set(bool on);

/**
 * @brief  Returns true once per debounced button press.
 *
 * The EXTI interrupt only records the falling edge; the press is
 * confirmed here (main loop context) if the pin is still low after
 * FA_BUTTON_DEBOUNCE_MS. Call this function periodically.
 */
bool bsp_button_take_press(void);

/** Called from the EXTI IRQ handler. */
void bsp_button_irq(void);

#endif /* BSP_GPIO_H */
