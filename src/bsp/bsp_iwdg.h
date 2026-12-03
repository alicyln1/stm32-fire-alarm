/**
 * @file    bsp_iwdg.h
 * @brief   Independent watchdog (enabled with FA_CFG_USE_IWDG = 1).
 */
#ifndef BSP_IWDG_H
#define BSP_IWDG_H

#include <stdbool.h>

/** Starts the IWDG with a ~2 s timeout (LSI 32 kHz / 64 / 1000). */
void bsp_iwdg_init(void);

/** Reloads the watchdog counter. */
void bsp_iwdg_refresh(void);

/** true if the last reset was caused by the watchdog. */
bool bsp_iwdg_caused_reset(void);

#endif /* BSP_IWDG_H */
