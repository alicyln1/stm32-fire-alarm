/**
 * @file    main.h
 * @brief   Application entry point declarations.
 */
#ifndef MAIN_H
#define MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Unrecoverable error handler. Disables interrupts, drives the
 *         outputs to a safe pattern and waits for the watchdog reset.
 */
void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* MAIN_H */
