/* LED-modul – a hardverréteg (lásd led_hw.h) */
#include "led_hw.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "board.h"

#define N LED_HW_DMA_PERIODS
#define FULL LED_HW_PWM_FULL

static led_app_t *s_app;

/* ---- PWM-pufferek (DMA → TIMx->DMAR, burst) ---- */
static uint16_t s_tim1[2 * N][3];  /* CH1, CH2 (a periódus végén), CH3 */
static uint16_t s_tim15[2 * N][2]; /* CH4, CH5 (a periódus végén) */
static uint16_t s_tim16[2 * N][1]; /* CH6 */
static uint16_t s_fill[N * LED_CH];

static volatile bool s_enabled;
static uint16_t s_vdda_mv = 3300;

/* ---- ADC ---- */
enum {
    R_I0, R_VBUS, R_I1, R_RAIL, R_I2, R_VIN, R_I3, R_T,
    R_DS1, R_DS2, R_DS3, R_DS4, R_DS5, R_DS6, R_VREF, R_TMCU,
    R_COUNT
};
#define ADC_SCANS 8 /* a DMA-puffer: 8 kör; félpuffer = 4 kör ≈ 0,35 ms */
static ADC_HandleTypeDef s_adc;
static DMA_HandleTypeDef s_adc_dma;
static uint16_t s_adc_buf[ADC_SCANS * R_COUNT];
static volatile uint32_t s_acc[R_COUNT];
static volatile uint32_t s_acc_n;
static volatile uint16_t s_imax_raw; /* az önteszthez */

static DAC_HandleTypeDef s_dac;
static COMP_HandleTypeDef s_comp;

/* ---- utolsó mérések (kiíráshoz) ---- */
static mp_led_meas_t s_meas;
static uint16_t s_drain_mv[LED_CH];
static uint32_t s_next_meas_ms, s_next_drain_ms;

/* ---- önteszt (D125) ---- */
static int8_t s_st_ch = -1;
static uint32_t s_st_until;

/* ==================================================================================================== PWM */

static void gpio_af(GPIO_TypeDef *port, uint32_t pins, uint8_t af)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = pins;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLDOWN; /* reset és beállítás alatt is alacsony (a gate-driver bemenete) */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = af;
    HAL_GPIO_Init(port, &g);
}

/* Közös időzítő-beállítás: PWM, előtöltés, break a COMP2-ről, kimenet KI (MOE = 0) */
static void tim_setup(TIM_TypeDef *t, uint32_t ccmr1, uint32_t ccmr2, uint32_t ccer, uint32_t dbl, uint32_t or2,
                      const uint16_t *ccr0)
{
    t->CR1 = 0;
    t->PSC = 0;
    t->ARR = FULL - 1u;
    t->CR1 = TIM_CR1_ARPE;
    t->CCMR1 = ccmr1;
    t->CCMR2 = ccmr2;
    t->CCER = ccer;
    /* break: aktív magas (COMP2 kimenete magas = túláram), szűrő 8 × fCK (100 ns), nincs automatikus
     * visszakapcsolás; OSSR/OSSI = 1 → MOE = 0 esetén a kimenet az üresjárati szinten (alacsony) marad */
    t->BDTR = TIM_BDTR_BKE | TIM_BDTR_BKP | (3u << TIM_BDTR_BKF_Pos) | TIM_BDTR_OSSR | TIM_BDTR_OSSI;
    t->OR2 = or2; /* BKINE = 0 (a PB12 a DRV_EN, nem break-láb!), BKCMP2E = 1 */
    t->DCR = (dbl << TIM_DCR_DBL_Pos) | (((uint32_t)offsetof(TIM_TypeDef, CCR1) / 4u) << TIM_DCR_DBA_Pos);
    /* kezdő CCR-ek (minden KI) – csak a létező csatornák (DBL + 1 darab) */
    t->CCR1 = ccr0[0];
    if (dbl >= 1u) t->CCR2 = ccr0[1];
    if (dbl >= 2u) t->CCR3 = ccr0[2];
    t->EGR = TIM_EGR_UG; /* az előtöltött regiszterek betöltése (a DMA-kérés még tiltva) */
    t->SR = 0;
    t->DIER = TIM_DIER_UDE;
}

#define OC_PWM1 (6u) /* aktív, amíg CNT < CCR */
#define OC_PWM2 (7u) /* aktív, ha CNT ≥ CCR → a periódus végén */

static void dma_ch(DMA_Channel_TypeDef *ch, volatile uint32_t *periph, void *mem, uint32_t count, bool irq)
{
    ch->CCR = 0;
    ch->CPAR = (uint32_t)periph;
    ch->CMAR = (uint32_t)mem;
    ch->CNDTR = count;
    ch->CCR = DMA_CCR_DIR | DMA_CCR_CIRC | DMA_CCR_MINC | DMA_CCR_PSIZE_0 | DMA_CCR_MSIZE_0 | DMA_CCR_PL_1 |
              (irq ? (DMA_CCR_HTIE | DMA_CCR_TCIE) : 0u);
}

static void pwm_init(void)
{
    __HAL_RCC_TIM1_CLK_ENABLE();
    __HAL_RCC_TIM15_CLK_ENABLE();
    __HAL_RCC_TIM16_CLK_ENABLE();
    __HAL_RCC_DMA1_CLK_ENABLE();

    /* a pufferek: minden KI (a PWM2-es csatornán a CCR = FULL jelenti a 0 %-ot) */
    for (unsigned p = 0; p < 2 * N; p++) {
        s_tim1[p][0] = 0;
        s_tim1[p][1] = FULL;
        s_tim1[p][2] = 0;
        s_tim15[p][0] = 0;
        s_tim15[p][1] = FULL;
        s_tim16[p][0] = 0;
    }

    /* TIM1: CH1 PWM1, CH2 PWM2, CH3 PWM1 – előtöltéssel */
    tim_setup(TIM1, (OC_PWM1 << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (OC_PWM2 << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE,
              (OC_PWM1 << TIM_CCMR2_OC3M_Pos) | TIM_CCMR2_OC3PE, TIM_CCER_CC1E | TIM_CCER_CC2E | TIM_CCER_CC3E, 2u,
              TIM1_OR2_BKCMP2E, s_tim1[0]);
    /* TIM15: CH1 PWM1, CH2 PWM2 */
    tim_setup(TIM15, (OC_PWM1 << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE | (OC_PWM2 << TIM_CCMR1_OC2M_Pos) | TIM_CCMR1_OC2PE,
              0, TIM_CCER_CC1E | TIM_CCER_CC2E, 1u, TIM15_OR2_BKCMP2E, s_tim15[0]);
    /* TIM16: CH1 PWM1 */
    tim_setup(TIM16, (OC_PWM1 << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE, 0, TIM_CCER_CC1E, 0u, TIM16_OR2_BKCMP2E, s_tim16[0]);

    /* DMA1: Ch6 = TIM1_UP (req 7), Ch5 = TIM15_UP (req 7), Ch3 = TIM16_UP (req 4) – CubeMX-adatbázis */
    DMA1_CSELR->CSELR = (DMA1_CSELR->CSELR & ~(DMA_CSELR_C3S | DMA_CSELR_C5S | DMA_CSELR_C6S)) |
                        (4u << DMA_CSELR_C3S_Pos) | (7u << DMA_CSELR_C5S_Pos) | (7u << DMA_CSELR_C6S_Pos);
    dma_ch(DMA1_Channel6, &TIM1->DMAR, s_tim1, 2 * N * 3, true);
    dma_ch(DMA1_Channel5, &TIM15->DMAR, s_tim15, 2 * N * 2, false);
    dma_ch(DMA1_Channel3, &TIM16->DMAR, s_tim16, 2 * N * 1, false);
    HAL_NVIC_SetPriority(DMA1_Channel6_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel6_IRQn);

    /* a lábak csak most kapcsolnak az időzítőre (addig lehúzott bemenet) */
    gpio_af(GPIOA, GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10, GPIO_AF1_TIM1);
    gpio_af(GPIOB, GPIO_PIN_14 | GPIO_PIN_15, GPIO_AF14_TIM15);
    gpio_af(GPIOB, GPIO_PIN_8, GPIO_AF14_TIM16);

    /* break-megszakítás (csak a TIM1-é – mindhárom időzítő ugyanarról a COMP2-ről áll le) */
    HAL_NVIC_SetPriority(TIM1_BRK_TIM15_IRQn, 0, 0);
    HAL_NVIC_EnableIRQ(TIM1_BRK_TIM15_IRQn);
}

/* a megadott félpuffer (0 / 1) feltöltése a motorból */
static void fill_half(unsigned half)
{
    led_fill(&s_app->eng, s_fill, N);
    unsigned base = half * N;
    for (unsigned p = 0; p < N; p++) {
        const uint16_t *c = &s_fill[p * LED_CH];
        s_tim1[base + p][0] = c[0];
        s_tim1[base + p][1] = (uint16_t)(FULL - c[1]);
        s_tim1[base + p][2] = c[2];
        s_tim15[base + p][0] = c[3];
        s_tim15[base + p][1] = (uint16_t)(FULL - c[4]);
        s_tim16[base + p][0] = c[5];
    }
}

void DMA1_Channel6_IRQHandler(void)
{
    uint32_t isr = DMA1->ISR;
    if (isr & DMA_ISR_HTIF6) {
        DMA1->IFCR = DMA_IFCR_CHTIF6;
        fill_half(0);
    }
    if (isr & DMA_ISR_TCIF6) {
        DMA1->IFCR = DMA_IFCR_CTCIF6;
        fill_half(1);
    }
    if (isr & DMA_ISR_TEIF6) DMA1->IFCR = DMA_IFCR_CTEIF6;
}

void TIM1_BRK_TIM15_IRQHandler(void)
{
    if (TIM1->SR & TIM_SR_BIF) {
        TIM1->SR = ~TIM_SR_BIF;
        TIM1->DIER &= ~TIM_DIER_BIE; /* a led_hw_rearm engedélyezi újra – ne ismétlődjön, amíg tart */
        if (s_app) led_app_on_break(s_app);
    }
    TIM15->SR = ~TIM_SR_BIF;
}

/* ==================================================================================================== DAC + COMP2 */

static void protect_init(void)
{
    GPIO_InitTypeDef g = {0};
    g.Mode = GPIO_MODE_ANALOG;
    g.Pin = GPIO_PIN_4; /* DAC1_OUT1 (és tesztpont) */
    HAL_GPIO_Init(GPIOA, &g);

    __HAL_RCC_DAC1_CLK_ENABLE();
    s_dac.Instance = DAC1;
    if (HAL_DAC_Init(&s_dac) != HAL_OK) board_fail("DAC");
    DAC_ChannelConfTypeDef dc = {0};
    dc.DAC_SampleAndHold = DAC_SAMPLEANDHOLD_DISABLE;
    dc.DAC_Trigger = DAC_TRIGGER_NONE;
    dc.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
    dc.DAC_ConnectOnChipPeripheral = DAC_CHIPCONNECT_ENABLE; /* a lábra ÉS a COMP2-be */
    dc.DAC_UserTrimming = DAC_TRIMMING_FACTORY;
    if (HAL_DAC_ConfigChannel(&s_dac, &dc, DAC_CHANNEL_1) != HAL_OK) board_fail("DAC csatorna");
    led_hw_set_trip_ma(LED_APP_DEFAULT_TRIP_MA);
    HAL_DAC_Start(&s_dac, DAC_CHANNEL_1);

    __HAL_RCC_SYSCFG_CLK_ENABLE();
    s_comp.Instance = COMP2;
    s_comp.Init.NonInvertingInput = COMP_INPUT_PLUS_IO3; /* PA3 = I_SENSE */
    s_comp.Init.InvertingInput = COMP_INPUT_MINUS_DAC1_CH1;
    s_comp.Init.Hysteresis = COMP_HYSTERESIS_LOW;
    s_comp.Init.OutputPol = COMP_OUTPUTPOL_NONINVERTED;
    s_comp.Init.Mode = COMP_POWERMODE_HIGHSPEED;
    s_comp.Init.BlankingSrce = COMP_BLANKINGSRC_NONE;
    s_comp.Init.WindowMode = COMP_WINDOWMODE_DISABLE;
    s_comp.Init.TriggerMode = COMP_TRIGGERMODE_NONE;
    if (HAL_COMP_Init(&s_comp) != HAL_OK || HAL_COMP_Start(&s_comp) != HAL_OK) board_fail("COMP2");
}

void led_hw_set_trip_ma(uint16_t ma)
{
    /* 50 mV/A → mV = mA / 20 */
    uint32_t mv = ma / LED_HW_I_MA_PER_MV;
    uint32_t code = mv * 4095u / s_vdda_mv;
    if (code > 4095u) code = 4095u;
    HAL_DAC_SetValue(&s_dac, DAC_CHANNEL_1, DAC_ALIGN_12B_R, code);
}

/* ==================================================================================================== ADC */

static const uint32_t s_rank_ch[R_COUNT] = {
    [R_I0] = ADC_CHANNEL_8,     [R_VBUS] = ADC_CHANNEL_2,  [R_I1] = ADC_CHANNEL_8,  [R_RAIL] = ADC_CHANNEL_3,
    [R_I2] = ADC_CHANNEL_8,     [R_VIN] = ADC_CHANNEL_16,  [R_I3] = ADC_CHANNEL_8,  [R_T] = ADC_CHANNEL_4,
    [R_DS1] = ADC_CHANNEL_5,    [R_DS2] = ADC_CHANNEL_6,   [R_DS3] = ADC_CHANNEL_7, [R_DS4] = ADC_CHANNEL_12,
    [R_DS5] = ADC_CHANNEL_10,   [R_DS6] = ADC_CHANNEL_11,  [R_VREF] = ADC_CHANNEL_VREFINT,
    [R_TMCU] = ADC_CHANNEL_TEMPSENSOR,
};
static const uint32_t s_rank_no[R_COUNT] = {
    ADC_REGULAR_RANK_1,  ADC_REGULAR_RANK_2,  ADC_REGULAR_RANK_3,  ADC_REGULAR_RANK_4,
    ADC_REGULAR_RANK_5,  ADC_REGULAR_RANK_6,  ADC_REGULAR_RANK_7,  ADC_REGULAR_RANK_8,
    ADC_REGULAR_RANK_9,  ADC_REGULAR_RANK_10, ADC_REGULAR_RANK_11, ADC_REGULAR_RANK_12,
    ADC_REGULAR_RANK_13, ADC_REGULAR_RANK_14, ADC_REGULAR_RANK_15, ADC_REGULAR_RANK_16,
};

static bool is_i(unsigned r) { return r == R_I0 || r == R_I1 || r == R_I2 || r == R_I3; }

static void adc_init(void)
{
    GPIO_InitTypeDef g = {0};
    g.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;
    g.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3 | GPIO_PIN_5 | GPIO_PIN_6 | GPIO_PIN_7;
    HAL_GPIO_Init(GPIOA, &g); /* DS1–3, I_SENSE (+ COMP2+), DS5, DS6, DS4 */
    g.Pin = GPIO_PIN_1 | GPIO_PIN_2 | GPIO_PIN_3;
    HAL_GPIO_Init(GPIOC, &g); /* VBUS, V_RAIL, T_SENSE */
    g.Pin = GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g); /* VIN */

    __HAL_RCC_ADC_CLK_ENABLE();
    __HAL_RCC_ADC_CONFIG(RCC_ADCCLKSOURCE_SYSCLK);
    s_adc.Instance = ADC1;
    s_adc.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4; /* 20 MHz */
    s_adc.Init.Resolution = ADC_RESOLUTION_12B;
    s_adc.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    s_adc.Init.ScanConvMode = ADC_SCAN_ENABLE;
    s_adc.Init.EOCSelection = ADC_EOC_SEQ_CONV;
    s_adc.Init.LowPowerAutoWait = DISABLE;
    s_adc.Init.ContinuousConvMode = ENABLE;
    s_adc.Init.NbrOfConversion = R_COUNT;
    s_adc.Init.DiscontinuousConvMode = DISABLE;
    s_adc.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    s_adc.Init.DMAContinuousRequests = ENABLE;
    s_adc.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    s_adc.Init.OversamplingMode = DISABLE;
    if (HAL_ADC_Init(&s_adc) != HAL_OK) board_fail("ADC");

    for (unsigned r = 0; r < R_COUNT; r++) {
        ADC_ChannelConfTypeDef c = {0};
        c.Channel = s_rank_ch[r];
        c.Rank = s_rank_no[r];
        c.SamplingTime = is_i(r)                         ? ADC_SAMPLETIME_24CYCLES_5   /* INA181 + 1 k: kis ellenállás */
                         : (r == R_VREF || r == R_TMCU) ? ADC_SAMPLETIME_247CYCLES_5 /* belső: ≥ 4–5 µs */
                                                        : ADC_SAMPLETIME_92CYCLES_5;
        c.SingleDiff = ADC_SINGLE_ENDED;
        c.OffsetNumber = ADC_OFFSET_NONE;
        if (HAL_ADC_ConfigChannel(&s_adc, &c) != HAL_OK) board_fail("ADC csatorna");
    }
    if (HAL_ADCEx_Calibration_Start(&s_adc, ADC_SINGLE_ENDED) != HAL_OK) board_fail("ADC kalibráció");

    /* DMA1 Ch1 = ADC1 (req 0), körkörös */
    s_adc_dma.Instance = DMA1_Channel1;
    s_adc_dma.Init.Request = DMA_REQUEST_0;
    s_adc_dma.Init.Direction = DMA_PERIPH_TO_MEMORY;
    s_adc_dma.Init.PeriphInc = DMA_PINC_DISABLE;
    s_adc_dma.Init.MemInc = DMA_MINC_ENABLE;
    s_adc_dma.Init.PeriphDataAlignment = DMA_PDATAALIGN_HALFWORD;
    s_adc_dma.Init.MemDataAlignment = DMA_MDATAALIGN_HALFWORD;
    s_adc_dma.Init.Mode = DMA_CIRCULAR;
    s_adc_dma.Init.Priority = DMA_PRIORITY_MEDIUM;
    if (HAL_DMA_Init(&s_adc_dma) != HAL_OK) board_fail("ADC DMA");
    __HAL_LINKDMA(&s_adc, DMA_Handle, s_adc_dma);
    HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);
}

static void adc_accumulate(const uint16_t *buf)
{
    uint16_t imax = s_imax_raw;
    for (unsigned s = 0; s < ADC_SCANS / 2; s++) {
        const uint16_t *v = &buf[s * R_COUNT];
        for (unsigned r = 0; r < R_COUNT; r++) {
            s_acc[r] += v[r];
            if (is_i(r) && v[r] > imax) imax = v[r];
        }
    }
    s_imax_raw = imax;
    s_acc_n += ADC_SCANS / 2;
}

void HAL_ADC_ConvHalfCpltCallback(ADC_HandleTypeDef *h)
{
    (void)h;
    adc_accumulate(&s_adc_buf[0]);
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *h)
{
    (void)h;
    adc_accumulate(&s_adc_buf[(ADC_SCANS / 2) * R_COUNT]);
}

void DMA1_Channel1_IRQHandler(void) { HAL_DMA_IRQHandler(&s_adc_dma); }

/* ==================================================================================================== API */

void led_hw_init(led_app_t *app)
{
    s_app = app;
    /* DRV_EN (PB12) alacsony: a gate-driverek tiltva */
    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_12;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &g);

    protect_init();
    pwm_init();
    adc_init();
}

void led_hw_start(void)
{
    if (HAL_ADC_Start_DMA(&s_adc, (uint32_t *)s_adc_buf, ADC_SCANS * R_COUNT) != HAL_OK) board_fail("ADC indítás");

    /* fázistolás (D99): a TIM15 1/3, a TIM16 2/3 periódussal a TIM1 után kezd új periódust */
    TIM1->CNT = 0;
    TIM15->CNT = FULL - FULL / 3u;
    TIM16->CNT = FULL - 2u * FULL / 3u;
    DMA1_Channel3->CCR |= DMA_CCR_EN;
    DMA1_Channel5->CCR |= DMA_CCR_EN;
    DMA1_Channel6->CCR |= DMA_CCR_EN;
    __disable_irq();
    TIM1->CR1 |= TIM_CR1_CEN;
    TIM15->CR1 |= TIM_CR1_CEN;
    TIM16->CR1 |= TIM_CR1_CEN;
    __enable_irq();
}

void led_hw_enable(bool on)
{
    s_enabled = on;
    if (on) {
        led_hw_rearm();
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
    } else {
        HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
        TIM1->BDTR &= ~TIM_BDTR_MOE;
        TIM15->BDTR &= ~TIM_BDTR_MOE;
        TIM16->BDTR &= ~TIM_BDTR_MOE;
    }
}

void led_hw_rearm(void)
{
    if (!s_enabled) return;
    TIM1->SR = ~TIM_SR_BIF;
    TIM15->SR = ~TIM_SR_BIF;
    TIM16->SR = ~TIM_SR_BIF;
    TIM1->BDTR |= TIM_BDTR_MOE; /* ha a túláram még tart, a hardver azonnal visszaejti */
    TIM15->BDTR |= TIM_BDTR_MOE;
    TIM16->BDTR |= TIM_BDTR_MOE;
    TIM1->DIER |= TIM_DIER_BIE;
}

static uint16_t raw_mv(uint32_t raw) { return (uint16_t)(raw * s_vdda_mv / 4095u); }

void led_hw_poll(uint32_t now_ms)
{
    /* 100 Hz: átlagok */
    if ((int32_t)(now_ms - s_next_meas_ms) < 0) return;
    s_next_meas_ms = now_ms + 10u;

    uint32_t acc[R_COUNT], n;
    __disable_irq();
    for (unsigned r = 0; r < R_COUNT; r++) {
        acc[r] = s_acc[r];
        s_acc[r] = 0;
    }
    n = s_acc_n;
    s_acc_n = 0;
    __enable_irq();
    if (!n) return;

    uint32_t avg[R_COUNT];
    for (unsigned r = 0; r < R_COUNT; r++) avg[r] = (acc[r] + n / 2u) / n;
    if (avg[R_VREF]) s_vdda_mv = (uint16_t)__HAL_ADC_CALC_VREFANALOG_VOLTAGE(avg[R_VREF], ADC_RESOLUTION_12B);

    uint32_t i_raw = (avg[R_I0] + avg[R_I1] + avg[R_I2] + avg[R_I3] + 2u) / 4u;
    s_meas.current_ma = (uint16_t)(raw_mv(i_raw) * LED_HW_I_MA_PER_MV);
    s_meas.rail_mv = (uint16_t)(raw_mv(avg[R_RAIL]) * LED_HW_RAIL_DIV_NUM / LED_HW_RAIL_DIV_DEN);
    s_meas.vin_mv = (uint16_t)(raw_mv(avg[R_VIN]) * LED_HW_VIN_DIV_NUM / LED_HW_VIN_DIV_DEN);
    s_meas.temp = (int16_t)(((int32_t)raw_mv(avg[R_T]) - 400) * 100 / 195); /* MCP9701A: 400 mV + 19,5 mV/°C */
    led_app_set_meas(s_app, &s_meas);
    s_app->vbus_mv = (uint16_t)(raw_mv(avg[R_VBUS]) * LED_HW_VBUS_DIV);
    s_app->mcu_temp = (int16_t)(__HAL_ADC_CALC_TEMPERATURE(s_vdda_mv, avg[R_TMCU], ADC_RESOLUTION_12B) * 10);

    /* 10 Hz: drain-diagnosztika (D65) */
    if ((int32_t)(now_ms - s_next_drain_ms) >= 0) {
        s_next_drain_ms = now_ms + 100u;
        static const uint8_t ds[LED_CH] = {R_DS1, R_DS2, R_DS3, R_DS4, R_DS5, R_DS6};
        for (unsigned ch = 0; ch < LED_CH; ch++)
            s_drain_mv[ch] = (uint16_t)((uint32_t)raw_mv(avg[ds[ch]]) * LED_HW_DRAIN_DIV_NUM / LED_HW_DRAIN_DIV_DEN);
        led_app_set_drains(s_app, s_drain_mv);
    }

    /* Önteszt (D125): az első felkapcsoláskor a csatorna csúcsárama. Egyszerűsített mérés: 30 ms alatt a
     * legnagyobb I_SENSE-minta (egy körben négyszer, véletlen fázisban a PWM-hez), ha a kitöltés ≥ 10 %.
     * Ha közben más csatorna is világít, a csúcs azokat is tartalmazhatja → a hardveren kimérendő. */
    uint8_t pend = led_selftest_pending(&s_app->eng);
    if (s_st_ch >= 0) {
        if ((int32_t)(now_ms - s_st_until) >= 0) {
            uint16_t peak = (uint16_t)(raw_mv(s_imax_raw) * LED_HW_I_MA_PER_MV);
            led_selftest_result(&s_app->eng, (uint8_t)s_st_ch, peak);
            printf("önteszt CH%d: csúcs %u mA\r\n", s_st_ch + 1, peak);
            s_st_ch = -1;
        }
    } else if (pend && s_enabled) {
        for (uint8_t ch = 0; ch < LED_CH; ch++) {
            if (!(pend & (1u << ch))) continue;
            if (s_app->eng.eff_fine[ch] < (uint32_t)FULL * 256u / 10u) continue;
            s_st_ch = (int8_t)ch;
            s_st_until = now_ms + 30u;
            s_imax_raw = 0;
            break;
        }
    }
}

void led_hw_print(void)
{
    printf("I %u mA · sín %u mV · VIN %u mV · %d,%d °C · VBUS %u mV · VDDA %u mV · MCU %d,%d °C\r\n", s_meas.current_ma,
           s_meas.rail_mv, s_meas.vin_mv, s_meas.temp / 10, (s_meas.temp < 0 ? -s_meas.temp : s_meas.temp) % 10,
           s_app->vbus_mv, s_vdda_mv, s_app->mcu_temp / 10, (s_app->mcu_temp < 0 ? -s_app->mcu_temp : s_app->mcu_temp) % 10);
    printf("drain mV: %u %u %u %u %u %u · szint:", s_drain_mv[0], s_drain_mv[1], s_drain_mv[2], s_drain_mv[3],
           s_drain_mv[4], s_drain_mv[5]);
    for (uint8_t ch = 0; ch < LED_CH; ch++) printf(" %u", led_level(&s_app->eng, ch));
    printf(" · %s%s\r\n", s_enabled ? "engedélyezve" : "TILTVA", (TIM1->BDTR & TIM_BDTR_MOE) ? "" : ", MOE = 0");
}
