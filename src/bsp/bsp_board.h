/**
 * @file    bsp_board.h
 * @brief   Board definition: pin map and build-time feature switches for the
 *          NUCLEO-C031C6 based fire alarm controller.
 *
 *   Signal          Pin    Peripheral       Notes
 *   -------------   ----   --------------   -----------------------------------
 *   SMOKE_AIN       PA0    ADC1_IN0         MQ-2 AOUT via 10k/20k divider
 *   TEMP_AIN        PA1    ADC1_IN1         10k NTC to GND, 10k to VDDA
 *   UART_TX         PA2    USART2_TX (AF1)  ST-LINK virtual COM port
 *   UART_RX         PA3    USART2_RX (AF1)  ST-LINK virtual COM port
 *   LED_HEARTBEAT   PA5    GPIO out         On-board LD4, toggles every sample
 *   BUZZER          PA7    GPIO out         NPN low-side driver
 *   RESET_BTN       PA8    GPIO in / EXTI8  Active low, internal pull-up
 *   LED_NORMAL      PB3    GPIO out         Green
 *   LED_ALARM       PB4    GPIO out         Red
 *   LED_FAULT       PB5    GPIO out         Yellow
 *
 *   TIM3 : 1 Hz time base for sensor sampling (update interrupt)
 *   TIM14: 4 kHz interrupt toggling the buzzer pin (passive buzzer builds only)
 */
#ifndef BSP_BOARD_H
#define BSP_BOARD_H

#include "stm32c0xx_hal.h"

/* ------------------------------------------------------------------------- */
/* Feature switches (set from platformio.ini)                                */
/* ------------------------------------------------------------------------- */

/** 1: enable the independent watchdog (real hardware).
 *  0: disabled (Wokwi does not model IWDG on STM32C0). */
#ifndef FA_CFG_USE_IWDG
#define FA_CFG_USE_IWDG             (1)
#endif

/** 0: active buzzer, driven with a static GPIO level (real hardware).
 *  1: passive buzzer, GPIO toggled at 2 kHz by TIM14 (audible in Wokwi). */
#ifndef FA_CFG_BUZZER_PASSIVE
#define FA_CFG_BUZZER_PASSIVE       (0)
#endif

/** 0: sensors are read from the ADC.
 *  1: sensor values come from the scripted simulator (fa_sim.c). */
#ifndef FA_CFG_SENSOR_SOURCE_SIM
#define FA_CFG_SENSOR_SOURCE_SIM    (0)
#endif

/** 1: sleep with WFI between interrupts (lower power). */
#ifndef FA_CFG_USE_WFI
#define FA_CFG_USE_WFI              (1)
#endif

/* ------------------------------------------------------------------------- */
/* Pin map                                                                   */
/* ------------------------------------------------------------------------- */
#define SMOKE_AIN_PORT          GPIOA
#define SMOKE_AIN_PIN           GPIO_PIN_0
#define SMOKE_ADC_CHANNEL       ADC_CHANNEL_0

#define TEMP_AIN_PORT           GPIOA
#define TEMP_AIN_PIN            GPIO_PIN_1
#define TEMP_ADC_CHANNEL        ADC_CHANNEL_1

#define UART_TX_PORT            GPIOA
#define UART_TX_PIN             GPIO_PIN_2
#define UART_RX_PORT            GPIOA
#define UART_RX_PIN             GPIO_PIN_3
#define UART_AF                 GPIO_AF1_USART2
#define UART_BAUDRATE           (115200U)

#define LED_HEARTBEAT_PORT      GPIOA
#define LED_HEARTBEAT_PIN       GPIO_PIN_5

#define BUZZER_PORT             GPIOA
#define BUZZER_PIN              GPIO_PIN_7

#define RESET_BTN_PORT          GPIOA
#define RESET_BTN_PIN           GPIO_PIN_8
#define RESET_BTN_IRQn          EXTI4_15_IRQn

#define LED_NORMAL_PORT         GPIOB
#define LED_NORMAL_PIN          GPIO_PIN_3
#define LED_ALARM_PORT          GPIOB
#define LED_ALARM_PIN           GPIO_PIN_4
#define LED_FAULT_PORT          GPIOB
#define LED_FAULT_PIN           GPIO_PIN_5

/* ------------------------------------------------------------------------- */
/* Interrupt priorities (Cortex-M0+: 0 = highest, 3 = lowest)                */
/* ------------------------------------------------------------------------- */
#define IRQ_PRIO_BUZZER         (1U)   /* tone generation, short ISR        */
#define IRQ_PRIO_TICK_TIMER     (2U)   /* 1 Hz sample tick                  */
#define IRQ_PRIO_BUTTON         (2U)   /* reset button                      */
/* SysTick uses TICK_INT_PRIORITY (3, lowest) from stm32c0xx_hal_conf.h     */

#endif /* BSP_BOARD_H */
