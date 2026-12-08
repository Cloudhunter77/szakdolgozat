/* HDC3020 – hőmérséklet és páratartalom (lásd hdc3020.h) */
#include "hdc3020.h"

#include <stdio.h>

#include "board.h"

#define ADDR (0x44u << 1)
#define CONV_MS 15u /* adatlap: 12,5 ms (LPM0) */
#define TIMEOUT_MS 5u

static I2C_HandleTypeDef s_i2c;
static uint32_t s_next_ms, s_read_at_ms, s_errors;
static bool s_busy, s_ok, s_reported;

static void i2c_init(void)
{
    __HAL_RCC_GPIOB_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_8 | GPIO_PIN_9;
    g.Mode = GPIO_MODE_AF_OD;
    g.Pull = GPIO_NOPULL; /* R371/R372 4k7 a lapon */
    g.Speed = GPIO_SPEED_FREQ_LOW;
    g.Alternate = GPIO_AF4_I2C1;
    HAL_GPIO_Init(GPIOB, &g);

    __HAL_RCC_I2C1_CONFIG(RCC_I2C1CLKSOURCE_PCLK1);
    __HAL_RCC_I2C1_CLK_ENABLE();
    s_i2c.Instance = I2C1;
    s_i2c.Init.Timing = 0x10909CECu; /* 100 kHz, PCLK1 = 80 MHz (CubeMX) */
    s_i2c.Init.OwnAddress1 = 0;
    s_i2c.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
    s_i2c.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
    s_i2c.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
    s_i2c.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
    if (HAL_I2C_Init(&s_i2c) != HAL_OK) board_fail("I2C");
    HAL_I2CEx_ConfigAnalogFilter(&s_i2c, I2C_ANALOGFILTER_ENABLE);
}

static uint8_t crc8(const uint8_t *d, unsigned n)
{
    uint8_t c = 0xFF;
    for (unsigned i = 0; i < n; i++) {
        c ^= d[i];
        for (int b = 0; b < 8; b++) c = (uint8_t)((c & 0x80u) ? ((unsigned)c << 1) ^ 0x31u : (unsigned)c << 1);
    }
    return c;
}

static void fail(const char *what)
{
    s_errors++;
    s_ok = false;
    s_busy = false;
    if (!s_reported) {
        printf("HDC3020: %s (cím 0x44) – újrapróbálja\r\n", what);
        s_reported = true;
    }
    /* beragadt busz ellen: újraindítás */
    HAL_I2C_DeInit(&s_i2c);
    i2c_init();
}

void hdc3020_init(void) { i2c_init(); }

bool hdc3020_poll(uint32_t now_ms, uint32_t period_ms, int16_t *temp_cdeg, uint16_t *rh_cpct)
{
    if (!s_busy) {
        if ((int32_t)(now_ms - s_next_ms) < 0) return false;
        s_next_ms = now_ms + period_ms;
        static const uint8_t cmd[2] = {0x24, 0x00};
        if (HAL_I2C_Master_Transmit(&s_i2c, ADDR, (uint8_t *)cmd, 2, TIMEOUT_MS) != HAL_OK) {
            fail("nincs válasz");
            return false;
        }
        s_busy = true;
        s_read_at_ms = now_ms + CONV_MS;
        return false;
    }
    if ((int32_t)(now_ms - s_read_at_ms) < 0) return false;
    s_busy = false;
    uint8_t d[6];
    if (HAL_I2C_Master_Receive(&s_i2c, ADDR, d, 6, TIMEOUT_MS) != HAL_OK) {
        fail("olvasási hiba");
        return false;
    }
    if (crc8(d, 2) != d[2] || crc8(&d[3], 2) != d[5]) {
        fail("CRC-hiba");
        return false;
    }
    uint32_t t = (uint32_t)d[0] << 8 | d[1], h = (uint32_t)d[3] << 8 | d[4];
    *temp_cdeg = (int16_t)(-4500 + (int32_t)((17500u * t + 32767u) / 65535u)); /* T = −45 + 175 · t / 65535 */
    *rh_cpct = (uint16_t)((10000u * h + 32767u) / 65535u);                     /* RH = 100 · h / 65535 */
    if (!s_ok && s_reported) printf("HDC3020: újra mér\r\n");
    s_ok = true;
    s_reported = false;
    return true;
}

bool hdc3020_ok(void) { return s_ok; }
uint32_t hdc3020_errors(void) { return s_errors; }
