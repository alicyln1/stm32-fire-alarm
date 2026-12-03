/**
 * @file    bsp_adc.c
 * @brief   ADC1 driver for the analog sensor inputs.
 *
 * Configuration
 *   - Clock          : PCLK / 2 = 24 MHz (synchronous, max 35 MHz on C0)
 *   - Resolution     : 12 bit, right aligned
 *   - Sequencer      : fixed (CHSELR bitmask); exactly one channel is enabled
 *                      at a time, the previous one is removed before a read
 *   - Trigger        : software, single conversion, polling
 *   - Sampling time  : 160.5 cycles (~6.7 us) -> suits the high source
 *                      impedance of the NTC divider (5 kOhm Thevenin)
 *
 * Polling is used on purpose: two channels x 8 samples at 1 Hz take well
 * below 1 ms, so DMA/interrupt complexity would not pay off.
 */
#include "bsp_adc.h"

#include "bsp_board.h"
#include "fa_config.h"
#include "main.h"

#define ADC_POLL_TIMEOUT_MS   (5U)

static ADC_HandleTypeDef s_hadc;
static uint32_t          s_active_channel;
static bool              s_channel_valid;

void HAL_ADC_MspInit(ADC_HandleTypeDef *hadc)
{
    GPIO_InitTypeDef gpio = { 0 };

    if (hadc->Instance != ADC1)
    {
        return;
    }

    __HAL_RCC_ADC_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    gpio.Pin  = SMOKE_AIN_PIN | TEMP_AIN_PIN;
    gpio.Mode = GPIO_MODE_ANALOG;
    gpio.Pull = GPIO_NOPULL;
    HAL_GPIO_Init(SMOKE_AIN_PORT, &gpio);
}

void HAL_ADC_MspDeInit(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1)
    {
        __HAL_RCC_ADC_CLK_DISABLE();
        HAL_GPIO_DeInit(SMOKE_AIN_PORT, SMOKE_AIN_PIN | TEMP_AIN_PIN);
    }
}

void bsp_adc_init(void)
{
    s_hadc.Instance                   = ADC1;
    s_hadc.Init.ClockPrescaler        = ADC_CLOCK_SYNC_PCLK_DIV2;
    s_hadc.Init.Resolution            = ADC_RESOLUTION_12B;
    s_hadc.Init.DataAlign             = ADC_DATAALIGN_RIGHT;
    s_hadc.Init.ScanConvMode          = ADC_SCAN_SEQ_FIXED;
    s_hadc.Init.EOCSelection          = ADC_EOC_SINGLE_CONV;
    s_hadc.Init.LowPowerAutoWait      = DISABLE;
    s_hadc.Init.LowPowerAutoPowerOff  = DISABLE;
    s_hadc.Init.ContinuousConvMode    = DISABLE;
    s_hadc.Init.NbrOfConversion       = 1U;
    s_hadc.Init.DiscontinuousConvMode = DISABLE;
    s_hadc.Init.ExternalTrigConv      = ADC_SOFTWARE_START;
    s_hadc.Init.ExternalTrigConvEdge  = ADC_EXTERNALTRIGCONVEDGE_NONE;
    s_hadc.Init.DMAContinuousRequests = DISABLE;
    s_hadc.Init.Overrun               = ADC_OVR_DATA_OVERWRITTEN;
    s_hadc.Init.SamplingTimeCommon1   = ADC_SAMPLETIME_160CYCLES_5;
    s_hadc.Init.OversamplingMode      = DISABLE;
    s_hadc.Init.TriggerFrequencyMode  = ADC_TRIGGER_FREQ_HIGH;

    if (HAL_ADC_Init(&s_hadc) != HAL_OK)
    {
        Error_Handler();
    }

    /* Offset calibration must run while the ADC is disabled, i.e. right
     * after init and before the first conversion. */
    if (HAL_ADCEx_Calibration_Start(&s_hadc) != HAL_OK)
    {
        Error_Handler();
    }
}

static bool config_channel(uint32_t channel, uint32_t rank)
{
    ADC_ChannelConfTypeDef cfg = { 0 };

    cfg.Channel      = channel;
    cfg.Rank         = rank;
    cfg.SamplingTime = ADC_SAMPLINGTIME_COMMON_1;

    return HAL_ADC_ConfigChannel(&s_hadc, &cfg) == HAL_OK;
}

static bool select_channel(uint32_t channel)
{
    if (s_channel_valid && (s_active_channel == channel))
    {
        return true;
    }

    /* In fixed sequencer mode every configured channel stays enabled in
     * CHSELR; remove the previous one so a conversion samples one input. */
    if (s_channel_valid && (!config_channel(s_active_channel, ADC_RANK_NONE)))
    {
        return false;
    }

    s_channel_valid = config_channel(channel, ADC_RANK_CHANNEL_NUMBER);
    s_active_channel = channel;
    return s_channel_valid;
}

bool bsp_adc_read(uint32_t channel, uint16_t *out)
{
    uint32_t sum = 0U;

    if ((out == NULL) || (!select_channel(channel)))
    {
        return false;
    }

    for (uint32_t i = 0U; i < FA_ADC_OVERSAMPLE; i++)
    {
        if (HAL_ADC_Start(&s_hadc) != HAL_OK)
        {
            return false;
        }
        if (HAL_ADC_PollForConversion(&s_hadc, ADC_POLL_TIMEOUT_MS) != HAL_OK)
        {
            (void)HAL_ADC_Stop(&s_hadc);
            return false;
        }
        sum += HAL_ADC_GetValue(&s_hadc);
        (void)HAL_ADC_Stop(&s_hadc);
    }

    *out = (uint16_t)((sum + (FA_ADC_OVERSAMPLE / 2U)) / FA_ADC_OVERSAMPLE);
    return true;
}
