/*
 * ModuNode – állapotjelző RGB LED (lásd status_led.h).
 *
 * Az állapotot a CHIP task állítja (status_led_refresh), a LED-et egy 250 ms-os esp_timer hajtja,
 * így a led_strip hívások mindig ugyanabból a taskból jönnek.
 */

#include <esp_log.h>
#include <esp_timer.h>
#include <led_strip.h>

#include <app/server/Server.h>
#include <platform/CHIPDeviceLayer.h>

#include "app_priv.h"
#include "status_led.h"

static const char *TAG = "status_led";

typedef enum {
    STATE_PAIRING,      // kék villog
    STATE_UNPAIRED,     // kék, halvány
    STATE_OFFLINE,      // sárga villog
    STATE_ONLINE,       // zöld, halvány
} led_state_t;

static led_strip_handle_t s_strip = nullptr;
static volatile led_state_t s_state = STATE_OFFLINE;
static volatile int s_identify_ticks = 0;     // > 0: hátralévő villogás (tick), < 0: STOP-ig villog
static uint32_t s_tick = 0;
static uint32_t s_last_rgb = 0xFFFFFFFF;

#define TICK_MS 250
#define IDENTIFY_EFFECT_TICKS (3000 / TICK_MS)
#define DIM 8           // halvány fény (0–255)
#define BRIGHT 40       // villogó fény (0–255), a WS2812 közelről nagyon erős

static void set_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    uint32_t rgb = (r << 16) | (g << 8) | b;
    if (rgb == s_last_rgb) {
        return;
    }
    s_last_rgb = rgb;
    led_strip_set_pixel(s_strip, 0, r, g, b);
    led_strip_refresh(s_strip);
}

static void tick_cb(void *arg)
{
    s_tick++;
    bool blink_on = (s_tick & 1);

    if (s_identify_ticks != 0) {
        if (s_identify_ticks > 0) {
            s_identify_ticks = s_identify_ticks - 1;
        }
        set_rgb(blink_on ? BRIGHT : 0, blink_on ? BRIGHT : 0, blink_on ? BRIGHT : 0);
        return;
    }

    switch (s_state) {
    case STATE_PAIRING:
        set_rgb(0, 0, blink_on ? BRIGHT : 0);
        break;
    case STATE_UNPAIRED:
        set_rgb(0, 0, DIM);
        break;
    case STATE_OFFLINE:
        set_rgb(blink_on ? BRIGHT : 0, blink_on ? BRIGHT / 2 : 0, 0);
        break;
    case STATE_ONLINE:
        set_rgb(0, DIM, 0);
        break;
    }
}

esp_err_t status_led_init()
{
    led_strip_config_t strip_config = {};
    strip_config.strip_gpio_num = STATUS_LED_GPIO;
    strip_config.max_leds = 1;
    strip_config.led_pixel_format = LED_PIXEL_FORMAT_GRB;
    strip_config.led_model = LED_MODEL_WS2812;

    led_strip_rmt_config_t rmt_config = {};
    rmt_config.clk_src = RMT_CLK_SRC_DEFAULT;
    rmt_config.resolution_hz = 10 * 1000 * 1000;

    esp_err_t err = led_strip_new_rmt_device(&strip_config, &rmt_config, &s_strip);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LED strip init failed: %d", err);
        return err;
    }
    led_strip_clear(s_strip);

    const esp_timer_create_args_t args = {
        .callback = tick_cb,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "status_led",
        .skip_unhandled_events = true,
    };
    esp_timer_handle_t timer;
    err = esp_timer_create(&args, &timer);
    if (err == ESP_OK) {
        err = esp_timer_start_periodic(timer, TICK_MS * 1000);
    }
    return err;
}

void status_led_refresh()
{
    chip::Server &server = chip::Server::GetInstance();
    bool commissioned = server.GetFabricTable().FabricCount() > 0;
    bool window_open = server.GetCommissioningWindowManager().IsCommissioningWindowOpen();
    bool attached = chip::DeviceLayer::ConnectivityMgr().IsThreadAttached();

    led_state_t state;
    if (!commissioned) {
        state = window_open ? STATE_PAIRING : STATE_UNPAIRED;
    } else {
        state = attached ? STATE_ONLINE : STATE_OFFLINE;
    }
    if (state != s_state) {
        ESP_LOGI(TAG, "Status: commissioned=%d window=%d thread=%d -> %d", commissioned, window_open, attached, state);
        s_state = state;
    }
}

void status_led_identify(bool on)
{
    s_identify_ticks = on ? -1 : 0;
}

void status_led_identify_effect()
{
    s_identify_ticks = IDENTIFY_EFFECT_TICKS;
}
