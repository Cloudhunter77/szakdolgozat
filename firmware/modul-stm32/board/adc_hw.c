/* Modulmag – folyamatos ADC-mérés (lásd adc_hw.h) */
#include "adc_hw.h"

#include "board.h"

#define SCANS 8u

static ADC_HandleTypeDef s_adc;
static DMA_HandleTypeDef s_dma;
static uint16_t s_buf[SCANS * BOARD_ADC_MAX];
static uint8_t s_n;
static int8_t s_vref_idx = -1, s_temp_idx = -1;

static const uint32_t s_rank[BOARD_ADC_MAX] = {
    ADC_REGULAR_RANK_1,  ADC_REGULAR_RANK_2,  ADC_REGULAR_RANK_3,  ADC_REGULAR_RANK_4,
    ADC_REGULAR_RANK_5,  ADC_REGULAR_RANK_6,  ADC_REGULAR_RANK_7,  ADC_REGULAR_RANK_8,
    ADC_REGULAR_RANK_9,  ADC_REGULAR_RANK_10, ADC_REGULAR_RANK_11, ADC_REGULAR_RANK_12,
    ADC_REGULAR_RANK_13, ADC_REGULAR_RANK_14, ADC_REGULAR_RANK_15, ADC_REGULAR_RANK_16,
};

void board_adc_start(const uint32_t *channels, uint8_t n)
{
    if (n == 0 || n > BOARD_ADC_MAX) board_fail("ADC: csatornaszám");
    s_n = n;

    __HAL_RCC_ADC_CLK_ENABLE();
    __HAL_RCC_ADC_CONFIG(RCC_ADCCLKSOURCE_SYSCLK);
    __HAL_RCC_DMA1_CLK_ENABLE();

    s_adc.Instance = ADC1;
    s_adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4; /* 20 MHz */
    s_adc.Init.Resolution = ADC_RESOLUTION_12B;
    s_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    s_adc.Init.ScanConvMode = ADC_SCAN_ENABLE;
    s_adc.Init.EOCSelection = ADC_EOC_SEQ_CONV;
    s_adc.Init.LowPowerAutoWait = DISABLE;
    s_adc.Init.ContinuousConvMode = ENABLE;
    s_adc.Init.NbrOfConversion = n;
    s_adc.Init.DiscontinuousConvMode = DISABLE;
    s_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    s_adc.Init.DMAContinuousRequests = ENABLE;
    s_adc.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    s_adc.Init.OversamplingMode = DISABLE;
    if (HAL_ADC_Init(&s_adc) != HAL_OK) board_fail("ADC");

    for (uint8_t i = 0; i < n; i++) {
        bool internal = channels[i] == ADC_CHANNEL_VREFINT || channels[i] == ADC_CHANNEL_TEMPSENSOR;
        if (channels[i] == ADC_CHANNEL_VREFINT) s_vref_idx = (int8_t)i;
        if (channels[i] == ADC_CHANNEL_TEMPSENSOR) s_temp_idx = (int8_t)i;
        ADC_ChannelConfTypeDef c = {0};
        c.Channel = channels[i];
        c.Rank = s_rank[i];
        /* belső csatorna: ≥ 4–5 µs mintavétel; a külsők osztón / soros 10 k-n át, kondenzátorral: 92,5 ciklus */
        c.SamplingTime = internal ? ADC_SAMPLETIME_247CYCLES_5 : ADC_SAMPLETIME_92CYCLES_5;
        c.SingleDiff = ADC_SINGLE_ENDED;
        c.OffsetNumber = ADC_OFFSET_NONE;
        if (HAL_ADC_ConfigChannel(&s_adc, &c) != HAL_OK) board_fail("ADC csatorna");
    }
    if (HAL_ADCEx_Calibration_Start(&s_adc, ADC_SINGLE_ENDED) != HAL_OK) board_fail("ADC kalibráció");

    /* DMA1 Ch1 = ADC1 (req 0), körkörös, megszakítás nélkül */
    s_dma.Instance = DMA1_Channel1;
    s_dma.Init.Request = DMA_REQUEST_0;
    s_dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    s_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    s_dma.Init.MemInc = DMA_MINC_ENABLE;
    s_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    s_dma.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    s_dma.Init.Mode = DMA_CIRCULAR;
    s_dma.Init.Priority = DMA_PRIORITY_LOW;
    if (HAL_DMA_Init(&s_dma) != HAL_OK) board_fail("ADC DMA");
    __HAL_LINKDMA(&s_adc, DMA_Handle, s_dma);
    if (HAL_ADC_Start_DMA(&s_adc, (uint32_t *)s_buf, SCANS * n) != HAL_OK) board_fail("ADC indítás");
    /* a HAL a félpuffer- és a kész-megszakítást bekapcsolja: nem kellenek, a puffert a hívó olvassa */
    __HAL_DMA_DISABLE_IT(&s_dma, DMA_IT_HT | DMA_IT_TC | DMA_IT_TE);
}

static uint32_t avg_raw(uint8_t idx)
{
    uint32_t sum = 0;
    for (uint32_t s = 0; s < SCANS; s++) sum += s_buf[s * s_n + idx];
    return (sum + SCANS / 2u) / SCANS;
}

uint16_t board_adc_vdda_mv(void)
{
    if (s_vref_idx < 0) return 3300u;
    uint32_t raw = avg_raw((uint8_t)s_vref_idx);
    return raw ? (uint16_t)__HAL_ADC_CALC_VREFANALOG_VOLTAGE(raw, ADC_RESOLUTION_12B) : 3300u;
}

uint16_t board_adc_mv(uint8_t idx)
{
    if (idx >= s_n) return 0;
    return (uint16_t)(avg_raw(idx) * board_adc_vdda_mv() / 4095u);
}

int16_t board_adc_mcu_temp(void)
{
    if (s_temp_idx < 0) return 0;
    return (int16_t)(__HAL_ADC_CALC_TEMPERATURE(board_adc_vdda_mv(), avg_raw((uint8_t)s_temp_idx), ADC_RESOLUTION_12B) * 10);
}
