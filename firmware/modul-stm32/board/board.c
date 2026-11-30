/* Modulmag – a lap közös hardverrétege (lásd board.h) */
#include "board.h"

#include <stdio.h>
#include <string.h>

UART_HandleTypeDef board_uart; /* syscalls.c: printf → USART3 */
static IWDG_HandleTypeDef s_iwdg;
static bool s_wdg_on;
static bool s_hse_ok;

/* ---- órajel ---- */

static bool clock_config(bool use_hse)
{
    RCC_OscInitTypeDef o = {0};
    if (use_hse) {
        o.OscillatorType = RCC_OSCILLATORTYPE_HSE;
        o.HSEState = RCC_HSE_ON;
        o.PLL.PLLSource = RCC_PLLSOURCE_HSE;
        o.PLL.PLLN = 20; /* 8 MHz / 1 × 20 = 160 MHz VCO */
    } else {
        o.OscillatorType = RCC_OSCILLATORTYPE_HSI;
        o.HSIState = RCC_HSI_ON;
        o.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
        o.PLL.PLLSource = RCC_PLLSOURCE_HSI;
        o.PLL.PLLN = 10; /* 16 MHz / 1 × 10 = 160 MHz VCO */
    }
    o.PLL.PLLState = RCC_PLL_ON;
    o.PLL.PLLM = 1;
    o.PLL.PLLP = RCC_PLLP_DIV7;
    o.PLL.PLLQ = RCC_PLLQ_DIV2;
    o.PLL.PLLR = RCC_PLLR_DIV2; /* 80 MHz */
    if (HAL_RCC_OscConfig(&o) != HAL_OK) return false;

    RCC_ClkInitTypeDef c = {0};
    c.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    c.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    c.AHBCLKDivider = RCC_SYSCLK_DIV1;
    c.APB1CLKDivider = RCC_HCLK_DIV1;
    c.APB2CLKDivider = RCC_HCLK_DIV1;
    return HAL_RCC_ClockConfig(&c, FLASH_LATENCY_4) == HAL_OK;
}

static void system_clock(void)
{
    __HAL_RCC_PWR_CLK_ENABLE();
    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);
    s_hse_ok = clock_config(true);
    /* Ha a kvarc nem indul (beültetési hiba), HSI16-ról megy tovább – az élesztéshez; a CAN-hoz ±1 % határeset */
    if (!s_hse_ok && !clock_config(false)) {
        for (;;) {
        }
    }
}

/* ---- GPIO, UART ---- */

static void gpio_init(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_GPIOH_CLK_ENABLE();

    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, GPIO_PIN_SET); /* LED KI */
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_13;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOC, &g);
}

static void uart_init(void)
{
    __HAL_RCC_USART3_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_4 | GPIO_PIN_5;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_PULLUP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF7_USART3;
    HAL_GPIO_Init(GPIOC, &g);

    board_uart.Instance = USART3;
    board_uart.Init.BaudRate = 115200;
    board_uart.Init.WordLength = UART_WORDLENGTH_8B;
    board_uart.Init.StopBits = UART_STOPBITS_1;
    board_uart.Init.Parity = UART_PARITY_NONE;
    board_uart.Init.Mode = UART_MODE_TX_RX;
    board_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    board_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    HAL_UART_Init(&board_uart);
}

void board_init(void)
{
    HAL_Init(); /* SysTick 1 ms */
    HAL_DBGMCU_EnableDBGSleepMode(); /* a főciklus __WFI-vel alszik – az SWD így is elérje */
    system_clock();
    HAL_InitTick(TICK_INT_PRIORITY);
    gpio_init();
    uart_init();
    printf("\r\n== modulmag STM32L433, %s, reset 0x%08lx ==\r\n", s_hse_ok ? "HSE 8 MHz" : "HSI16 (a kvarc NEM indult!)",
           (unsigned long)RCC->CSR);
    __HAL_RCC_CLEAR_RESET_FLAGS();
}

uint32_t board_ms(void) { return HAL_GetTick(); }

void board_uid(uint8_t uid[12])
{
    uint32_t w[3] = {HAL_GetUIDw0(), HAL_GetUIDw1(), HAL_GetUIDw2()};
    memcpy(uid, w, 12);
}

/* ---- HW-ID, HW_REV (egyszeri ADC-mérés) ---- */

static uint16_t adc_read(ADC_HandleTypeDef *h, uint32_t channel)
{
    ADC_ChannelConfTypeDef c = {0};
    c.Channel = channel;
    c.Rank = ADC_REGULAR_RANK_1;
    c.SamplingTime = ADC_SAMPLETIME_247CYCLES_5;
    c.SingleDiff = ADC_SINGLE_ENDED;
    c.OffsetNumber = ADC_OFFSET_NONE;
    if (HAL_ADC_ConfigChannel(h, &c) != HAL_OK) return 0;
    uint32_t sum = 0;
    for (int i = 0; i < 8; i++) {
        HAL_ADC_Start(h);
        HAL_ADC_PollForConversion(h, 10);
        sum += HAL_ADC_GetValue(h);
    }
    HAL_ADC_Stop(h);
    return (uint16_t)(sum / 8);
}

static uint8_t band(uint16_t raw) { return (uint8_t)(((uint32_t)raw * 15u + 2047u) / 4095u); } /* MODULMAG-SPEC 3.5 */

void board_read_bands(uint8_t *hw_id, uint8_t *hw_rev)
{
    GPIO_InitTypeDef g = {0};
    g.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;
    g.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOC, &g); /* PC0 – ADC1_IN1 */
    HAL_GPIO_Init(GPIOB, &g); /* PB0 – ADC1_IN15 */

    __HAL_RCC_ADC_CLK_ENABLE();
    __HAL_RCC_ADC_CONFIG(RCC_ADCCLKSOURCE_SYSCLK);
    ADC_HandleTypeDef h = {0};
    h.Instance = ADC1;
    h.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
    h.Init.Resolution = ADC_RESOLUTION_12B;
    h.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    h.Init.ScanConvMode = ADC_SCAN_DISABLE;
    h.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
    h.Init.ContinuousConvMode = DISABLE;
    h.Init.NbrOfConversion = 1;
    h.Init.ExternalTrigConv = ADC_SOFTWARE_START;
    h.Init.Overrun = ADC_OVR_DATA_OVERWRITTEN;
    uint16_t id = 0, rev = 0;
    if (HAL_ADC_Init(&h) == HAL_OK && HAL_ADCEx_Calibration_Start(&h, ADC_SINGLE_ENDED) == HAL_OK) {
        id = adc_read(&h, ADC_CHANNEL_1);
        rev = adc_read(&h, ADC_CHANNEL_15);
    }
    HAL_ADC_DeInit(&h);
    *hw_id = band(id);
    *hw_rev = band(rev);
    printf("HW-ID: %u (ADC %u) · HW_REV: %u (ADC %u)\r\n", *hw_id, id, *hw_rev, rev);
}

/* ---- állapot-LED ---- */

static board_led_mode_t s_led_mode = BOARD_LED_WAIT_ID;
static uint32_t s_identify_until;
static bool s_identify_req;
static uint8_t s_identify_s;

void board_led_mode(board_led_mode_t m) { s_led_mode = m; }

void board_led_identify(uint8_t seconds)
{
    s_identify_s = seconds;
    s_identify_req = true;
}

void board_led_tick(uint32_t now_ms)
{
    if (s_identify_req) {
        s_identify_req = false;
        s_identify_until = s_identify_s ? now_ms + s_identify_s * 1000u : now_ms;
    }
    bool on;
    if ((int32_t)(s_identify_until - now_ms) > 0) {
        on = (now_ms / 100u) & 1u; /* 5 Hz */
    } else {
        switch (s_led_mode) {
        case BOARD_LED_RUN: on = true; break;
        case BOARD_LED_ERROR: {
            uint32_t p = now_ms % 1000u;
            on = p < 100u || (p >= 200u && p < 300u);
            break;
        }
        default: on = (now_ms % 1000u) < 500u; break;
        }
    }
    HAL_GPIO_WritePin(GPIOC, GPIO_PIN_13, on ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

/* ---- watchdog, reset ---- */

void board_wdg_start(void)
{
    __HAL_DBGMCU_FREEZE_IWDG();
    s_iwdg.Instance = IWDG;
    s_iwdg.Init.Prescaler = IWDG_PRESCALER_32; /* LSI 32 kHz → 1 kHz */
    s_iwdg.Init.Reload = 1000;                 /* ~1 s */
    s_iwdg.Init.Window = IWDG_WINDOW_DISABLE;
    s_wdg_on = HAL_IWDG_Init(&s_iwdg) == HAL_OK;
}

void board_wdg_kick(void)
{
    if (s_wdg_on) HAL_IWDG_Refresh(&s_iwdg);
}

void board_reset(void)
{
    fflush(stdout);
    HAL_Delay(5);
    NVIC_SystemReset();
    for (;;) {
    }
}

void board_fail(const char *what)
{
    printf("HIBA: %s – újraindítás\r\n", what);
    HAL_Delay(100);
    board_reset();
}

void SysTick_Handler(void) { HAL_IncTick(); }
