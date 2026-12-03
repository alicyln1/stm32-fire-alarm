/**
 * @file    app.h
 * @brief   Fire alarm application: ties sensors, decision logic, outputs
 *          and reporting together.
 */
#ifndef APP_H
#define APP_H

/** Initializes all peripherals used by the application and prints the
 *  boot banner. Must be called after HAL_Init() and the clock setup. */
void app_init(void);

/** One iteration of the cooperative main loop. Never blocks for long. */
void app_poll(void);

#endif /* APP_H */
