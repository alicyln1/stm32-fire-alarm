/**
 * @file    bsp_gpio.c
 * @brief   Discrete I/O: status LEDs, buzzer and the alarm reset button.
 */
#include "bsp_gpio.h"

#include "bsp_board.h"
#include "bsp_timer.h"
#include "fa_config.h"

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin;
} pin_t;

static const pin_t k_leds[BSP_LED_COUNT] = {
    [BSP_LED_NORMAL]    = { LED_NORMAL_PORT,    LED_NORMAL_PIN    },
    [BSP_LED_ALARM]     = { LED_ALARM_PORT,     LED_ALARM_PIN     },
    [BSP_LED_FAULT]     = { LED_FAULT_PORT,     LED_FAULT_PIN     },
    [BSP_LED_HEARTBEAT] = { LED_HEARTBEAT_PORT, LED_HEARTBEAT_PIN },
};

/* Button state shared with the ISR. */
static volatile bool     s_btn_edge;
static volatile uint32_t s_btn_edge_ms;
static bool              s_btn_released = true;

void bsp_gpio_init(void)
{
    GPIO_InitTypeDef gpio = { 0 };

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    /* Outputs: set the safe (off) level BEFORE switching to output mode to
     * avoid glitches at start-up. */
    HAL_GPIO_WritePin(GPIOA, LED_HEARTBEAT_PIN | BUZZER_PIN, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(GPIOB, LED_NORMAL_PIN | LED_ALARM_PIN | LED_FAULT_PIN, GPIO_PIN_RESET);

    gpio.Mode  = GPIO_MODE_OUTPUT_PP;
    gpio.Pull  = GPIO_NOPULL;
    gpio.Speed = GPIO_SPEED_FREQ_LOW;

    gpio.Pin = LED_HEARTBEAT_PIN | BUZZER_PIN;
    HAL_GPIO_Init(GPIOA, &gpio);

    gpio.Pin = LED_NORMAL_PIN | LED_ALARM_PIN | LED_FAULT_PIN;
    HAL_GPIO_Init(GPIOB, &gpio);

    /* Reset button: active low, internal pull-up, interrupt on falling edge. */
    gpio.Pin  = RESET_BTN_PIN;
    gpio.Mode = GPIO_MODE_IT_FALLING;
    gpio.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(RESET_BTN_PORT, &gpio);

    HAL_NVIC_SetPriority(RESET_BTN_IRQn, IRQ_PRIO_BUTTON, 0U);
    HAL_NVIC_EnableIRQ(RESET_BTN_IRQn);

#if (FA_CFG_BUZZER_PASSIVE == 1)
    bsp_timer_tone_init();
#endif
}

void bsp_led_set(bsp_led_t led, bool on)
{
    if ((uint32_t)led < (uint32_t)BSP_LED_COUNT)
    {
        HAL_GPIO_WritePin(k_leds[led].port, k_leds[led].pin, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    }
}

void bsp_led_toggle(bsp_led_t led)
{
    if ((uint32_t)led < (uint32_t)BSP_LED_COUNT)
    {
        HAL_GPIO_TogglePin(k_leds[led].port, k_leds[led].pin);
    }
}

void bsp_buzzer_set(bool on)
{
#if (FA_CFG_BUZZER_PASSIVE == 1)
    bsp_timer_tone_enable(on);
#else
    HAL_GPIO_WritePin(BUZZER_PORT, BUZZER_PIN, on ? GPIO_PIN_SET : GPIO_PIN_RESET);
#endif
}

void bsp_button_irq(void)
{
    if (__HAL_GPIO_EXTI_GET_FALLING_IT(RESET_BTN_PIN) != 0U)
    {
        __HAL_GPIO_EXTI_CLEAR_FALLING_IT(RESET_BTN_PIN);
        if (!s_btn_edge)
        {
            s_btn_edge_ms = HAL_GetTick();
            s_btn_edge    = true;
        }
    }
}

bool bsp_button_take_press(void)
{
    const bool pin_low = (HAL_GPIO_ReadPin(RESET_BTN_PORT, RESET_BTN_PIN) == GPIO_PIN_RESET);

    /* Require a release between two presses (no auto-repeat while held). */
    if (!pin_low)
    {
        s_btn_released = true;
    }

    if (!s_btn_edge)
    {
        return false;
    }

    if ((HAL_GetTick() - s_btn_edge_ms) < FA_BUTTON_DEBOUNCE_MS)
    {
        return false; /* still bouncing, decide later */
    }

    s_btn_edge = false;

    if (pin_low && s_btn_released)
    {
        s_btn_released = false;
        return true;
    }

    return false; /* glitch or bounce on release */
}
