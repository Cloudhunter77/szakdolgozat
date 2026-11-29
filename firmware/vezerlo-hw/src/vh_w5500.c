/*
 * Vezérlő – W5500 nyers SPI-elérés (élesztéshez). SPI2: SCLK GPIO6, MOSI GPIO7, MISO GPIO2 (IO_MUX), CS GPIO10.
 * Keret (W5500 adatlap 2.2): [cím hi, cím lo, vezérlő bájt = BSB << 3 | RWB << 2 | OM (00 = változó hossz)], adat…
 */
#include <string.h>

#include "driver/spi_master.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "vh.h"

static spi_device_handle_t s_dev;
static bool s_bus;

esp_err_t vh_w5500_init(uint32_t clock_hz)
{
    vh_w5500_deinit();
    if (!s_bus) {
        spi_bus_config_t bc = {
            .mosi_io_num = VH_PIN_W5500_MOSI,
            .miso_io_num = VH_PIN_W5500_MISO,
            .sclk_io_num = VH_PIN_W5500_SCLK,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = 64,
        };
        esp_err_t e = spi_bus_initialize(SPI2_HOST, &bc, SPI_DMA_DISABLED);
        if (e != ESP_OK) return e;
        s_bus = true;
        gpio_config_t rst = {.pin_bit_mask = 1ULL << VH_PIN_W5500_RST, .mode = GPIO_MODE_OUTPUT};
        gpio_set_level(VH_PIN_W5500_RST, 1);
        gpio_config(&rst);
        gpio_set_level(VH_PIN_W5500_RST, 1);
    }
    spi_device_interface_config_t dc = {
        .mode = 0,
        .clock_speed_hz = (int)clock_hz,
        .spics_io_num = VH_PIN_W5500_CS,
        .queue_size = 1,
    };
    return spi_bus_add_device(SPI2_HOST, &dc, &s_dev);
}

void vh_w5500_deinit(void)
{
    if (s_dev) {
        spi_bus_remove_device(s_dev);
        s_dev = NULL;
    }
}

void vh_w5500_reset(void)
{
    gpio_set_level(VH_PIN_W5500_RST, 0);
    esp_rom_delay_us(1000); /* min. 500 µs */
    gpio_set_level(VH_PIN_W5500_RST, 1);
    vTaskDelay(pdMS_TO_TICKS(10)); /* PLL: ≤ 1 ms; ráhagyással */
}

static esp_err_t xfer(uint16_t addr, uint8_t ctrl, const uint8_t *wr, uint8_t *rd, uint8_t len)
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    if (len > 32) return ESP_ERR_INVALID_SIZE;
    uint8_t tx[35] = {(uint8_t)(addr >> 8), (uint8_t)addr, ctrl};
    uint8_t rx[35] = {0};
    if (wr) memcpy(tx + 3, wr, len);
    spi_transaction_t t = {.length = (size_t)(3 + len) * 8, .tx_buffer = tx, .rx_buffer = rx};
    esp_err_t e = spi_device_polling_transmit(s_dev, &t);
    if (e == ESP_OK && rd) memcpy(rd, rx + 3, len);
    return e;
}

esp_err_t vh_w5500_read(uint16_t addr, uint8_t block, uint8_t *buf, uint8_t len)
{
    return xfer(addr, (uint8_t)(block << 3), NULL, buf, len);
}

esp_err_t vh_w5500_write(uint16_t addr, uint8_t block, const uint8_t *buf, uint8_t len)
{
    return xfer(addr, (uint8_t)((block << 3) | 0x04), buf, NULL, len);
}

esp_err_t vh_w5500_raw(const uint8_t *tx, uint8_t *rx, uint8_t len)
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    spi_transaction_t t = {.length = (size_t)len * 8, .tx_buffer = tx, .rx_buffer = rx};
    return spi_device_polling_transmit(s_dev, &t);
}

void vh_w5500_miso_pull(int mode)
{
    gpio_set_pull_mode(VH_PIN_W5500_MISO, mode > 0 ? GPIO_PULLUP_ONLY : mode < 0 ? GPIO_PULLDOWN_ONLY : GPIO_FLOATING);
}

void vh_w5500_hold_reset(bool hold) { gpio_set_level(VH_PIN_W5500_RST, hold ? 0 : 1); }
