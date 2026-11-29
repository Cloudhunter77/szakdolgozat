/* Vezérlő – RGB LED (WS2812B-V5, GPIO8; az U9 74HCT14 vagy az R32 áthidalás – egyik sem invertál) – RMT */
#include "driver/rmt_tx.h"
#include "esp_rom_sys.h"
#include "vh.h"

static rmt_channel_handle_t s_chan;
static rmt_encoder_handle_t s_enc;

esp_err_t vh_rgb_init(void)
{
    if (s_chan) return ESP_OK;
    rmt_tx_channel_config_t cc = {
        .gpio_num = VH_PIN_RGB,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10000000, /* 0,1 µs */
        .mem_block_symbols = 48,
        .trans_queue_depth = 2,
    };
    esp_err_t e = rmt_new_tx_channel(&cc, &s_chan);
    if (e != ESP_OK) return e;
    /* WS2812B: 0 = 0,3 µs magas + 0,9 µs alacsony, 1 = 0,9 + 0,3 µs; MSB elöl */
    rmt_bytes_encoder_config_t ec = {
        .bit0 = {.level0 = 1, .duration0 = 3, .level1 = 0, .duration1 = 9},
        .bit1 = {.level0 = 1, .duration0 = 9, .level1 = 0, .duration1 = 3},
        .flags.msb_first = 1,
    };
    e = rmt_new_bytes_encoder(&ec, &s_enc);
    if (e != ESP_OK) return e;
    return rmt_enable(s_chan);
}

void vh_rgb_set(uint8_t r, uint8_t g, uint8_t b)
{
    if (!s_chan && vh_rgb_init() != ESP_OK) return;
    static uint8_t grb[3];
    grb[0] = g;
    grb[1] = r;
    grb[2] = b;
    rmt_transmit_config_t tc = {.loop_count = 0};
    if (rmt_transmit(s_chan, s_enc, grb, sizeof grb, &tc) != ESP_OK) return;
    rmt_tx_wait_all_done(s_chan, 10);
    rmt_encoder_reset(s_enc);
    esp_rom_delay_us(300); /* reset-idő (a -V5-nek > 280 µs alacsony) */
}
