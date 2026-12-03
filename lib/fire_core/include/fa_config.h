/**
 * @file    fa_config.h
 * @brief   Compile-time configuration of the fire alarm core.
 *
 * All thresholds can be overridden from the build system
 * (e.g. `-DFA_TEMP_ALARM_DC=600` in platformio.ini) without touching
 * the source code.
 *
 * Units used throughout the project:
 *   - Smoke       : millivolts at the ADC pin [mV]
 *   - Temperature : tenths of a degree Celsius [0.1 C] ("deci-Celsius", DC)
 */
#ifndef FA_CONFIG_H
#define FA_CONFIG_H

/* ------------------------------------------------------------------------- */
/* ADC                                                                       */
/* ------------------------------------------------------------------------- */
#ifndef FA_ADC_MAX_COUNT
#define FA_ADC_MAX_COUNT            (4095U)  /**< 12-bit full scale            */
#endif
#ifndef FA_ADC_VREF_MV
#define FA_ADC_VREF_MV              (3300U)  /**< VDDA on Nucleo-C031C6        */
#endif
#ifndef FA_ADC_OVERSAMPLE
#define FA_ADC_OVERSAMPLE           (8U)     /**< Samples averaged per reading */
#endif

/* ------------------------------------------------------------------------- */
/* Smoke sensor (MQ-2 module, analog output AOUT)                            */
/* ------------------------------------------------------------------------- */
/** Alarm level: smoke voltage at or above this value counts as "exceeded". */
#ifndef FA_SMOKE_ALARM_MV
#define FA_SMOKE_ALARM_MV           (1500)
#endif
/** Reset is accepted only when the smoke voltage has fallen below this value
 *  (hysteresis band between CLEAR and ALARM). */
#ifndef FA_SMOKE_CLEAR_MV
#define FA_SMOKE_CLEAR_MV           (1300)
#endif
/** Below this level the line is considered open (pull-down resistor wins,
 *  a powered MQ-2 never outputs ~0 V). */
#ifndef FA_SMOKE_OPEN_MV
#define FA_SMOKE_OPEN_MV            (50)
#endif

/* ------------------------------------------------------------------------- */
/* Temperature sensor (10k NTC, B = 3950, in a divider with 10k)             */
/* ------------------------------------------------------------------------- */
/** 57 C: typical static response temperature of an EN 54-5 class A1 heat
 *  detector. */
#ifndef FA_TEMP_ALARM_DC
#define FA_TEMP_ALARM_DC            (570)
#endif
#ifndef FA_TEMP_CLEAR_DC
#define FA_TEMP_CLEAR_DC            (520)
#endif
/** ADC counts above this value mean the NTC is missing (pin pulled to VREF
 *  by the series resistor) -> open circuit.  ~ -45 C. */
#ifndef FA_TEMP_OPEN_COUNT
#define FA_TEMP_OPEN_COUNT          (4030U)
#endif
/** ADC counts below this value mean the NTC/line is shorted to ground.
 *  ~ +135 C, physically implausible for an indoor sensor before the
 *  57 C alarm has already fired. */
#ifndef FA_TEMP_SHORT_COUNT
#define FA_TEMP_SHORT_COUNT         (110U)
#endif

/* ------------------------------------------------------------------------- */
/* Decision logic                                                            */
/* ------------------------------------------------------------------------- */
/** Consecutive over-threshold samples required to raise an alarm. */
#ifndef FA_ALARM_CONFIRM_COUNT
#define FA_ALARM_CONFIRM_COUNT      (3U)
#endif
/** Consecutive invalid samples required to declare a sensor fault. */
#ifndef FA_FAULT_CONFIRM_COUNT
#define FA_FAULT_CONFIRM_COUNT      (2U)
#endif
/** Consecutive valid samples required to clear a sensor fault. */
#ifndef FA_FAULT_RECOVER_COUNT
#define FA_FAULT_RECOVER_COUNT      (3U)
#endif

/* ------------------------------------------------------------------------- */
/* Timing                                                                    */
/* ------------------------------------------------------------------------- */
#ifndef FA_SAMPLE_PERIOD_MS
#define FA_SAMPLE_PERIOD_MS         (1000U)  /**< Sensor update period         */
#endif
#ifndef FA_BUTTON_DEBOUNCE_MS
#define FA_BUTTON_DEBOUNCE_MS       (40U)
#endif

/* ------------------------------------------------------------------------- */
/* Sanity checks                                                             */
/* ------------------------------------------------------------------------- */
#if (FA_SMOKE_CLEAR_MV >= FA_SMOKE_ALARM_MV)
#error "FA_SMOKE_CLEAR_MV must be lower than FA_SMOKE_ALARM_MV (hysteresis)"
#endif
#if (FA_TEMP_CLEAR_DC >= FA_TEMP_ALARM_DC)
#error "FA_TEMP_CLEAR_DC must be lower than FA_TEMP_ALARM_DC (hysteresis)"
#endif
#if (FA_ALARM_CONFIRM_COUNT == 0U) || (FA_ALARM_CONFIRM_COUNT > 255U)
#error "FA_ALARM_CONFIRM_COUNT must be in range 1..255"
#endif

#endif /* FA_CONFIG_H */
