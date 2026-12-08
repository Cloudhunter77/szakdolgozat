/*
 * Vezérlő v1 – Matter-híd (ESP32-C6, Thread) – #36, F1.
 *   indulás: önteszt (vezerlo-hw), Matter-node + Aggregator + a tárolt bridged endpointok (mb_init),
 *   esp_matter::start, a modulbusz feladata (vzt), konzol (saját parancsok, console.cpp; CHIP shell: `matter …`).
 * RGB LED: kék = párosításra vár, zöld = párosítva és a Thread él, sárga = nincs Thread, piros = önteszt-hiba,
 * fehér = azonosítás; parancs érkezésekor rövid, halvány kék villanás (legfeljebb 0,4 s-onként).
 * A LED egyben Matter-lámpa is (matter_bridge.cpp): amíg be van kapcsolva, a lámpa színét mutatja, nem az állapotot.
 */
#include <esp_err.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <esp_log.h>
#include <nvs_flash.h>

#include <esp_matter.h>
#include <esp_matter_console.h>
#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
#include <esp_openthread_types.h>
#include <platform/ESP32/OpenthreadLauncher.h>
/* a 802.15.4 a C6 saját rádióján (natív), nincs RCP / host */
#define ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG() {.radio_mode = RADIO_MODE_NATIVE}
#define ESP_OPENTHREAD_DEFAULT_HOST_CONFIG() {.host_connection_mode = HOST_CONNECTION_MODE_NONE}
#define ESP_OPENTHREAD_DEFAULT_PORT_CONFIG() {.storage_partition_name = "nvs", .netif_queue_size = 10, .task_queue_size = 10}
#endif
#include <app/InteractionModelEngine.h>
#include <app/server/CommissioningWindowManager.h>
#include <app/server/Server.h>

#include "mb.h"
#include "vh.h"
#include "vzt.h"

static const char *TAG = "app";

using namespace esp_matter;
using namespace chip::app::Clusters;

void console_register(void);

static bool s_post_fail, s_thread_up, s_identify;
static volatile bool s_lamp_on; /* a LED mint Matter-lámpa */
static uint8_t s_lamp[3];
static volatile bool s_blinking;
static uint8_t s_color[3] = {0, 0, 40};
static SemaphoreHandle_t s_rgb_mux; /* a CHIP-szál és az esp_timer is írja */
static esp_timer_handle_t s_blink_timer;
static int64_t s_last_blink_us;

static void rgb(uint8_t r, uint8_t g, uint8_t b)
{
    if (s_rgb_mux) xSemaphoreTake(s_rgb_mux, portMAX_DELAY);
    vh_rgb_set(r, g, b);
    if (s_rgb_mux) xSemaphoreGive(s_rgb_mux);
}

static void led_show(void)
{
    if (s_identify) return;
    if (s_lamp_on)
        rgb(s_lamp[0], s_lamp[1], s_lamp[2]);
    else if (!s_blinking)
        rgb(s_color[0], s_color[1], s_color[2]);
}

/* a CHIP-szálról (matter_bridge.cpp): a LED-lámpa állapota */
extern "C" void app_onboard_light(bool on, uint8_t r, uint8_t g, uint8_t b)
{
    s_lamp[0] = r;
    s_lamp[1] = g;
    s_lamp[2] = b;
    s_lamp_on = on;
    led_show();
}

static void led_set(uint8_t r, uint8_t g, uint8_t b)
{
    s_color[0] = r;
    s_color[1] = g;
    s_color[2] = b;
    led_show();
}

/* a CHIP-szálon hívandó (a fabric-táblát olvassa) */
static void led_refresh(void)
{
    if (s_post_fail) {
        led_set(40, 0, 0);
        return;
    }
    bool commissioned = chip::Server::GetInstance().GetFabricTable().FabricCount() > 0;
    if (!commissioned)
        led_set(0, 0, 30);
    else if (!s_thread_up)
        led_set(30, 20, 0);
    else
        led_set(0, 25, 0);
}

static void blink_end(void *arg)
{
    s_blinking = false;
    led_show();
}

/* parancs érkezett (a HA-ból vagy a konzolról) – rövid, halvány kék villanás */
extern "C" void app_cmd_blink(void)
{
    if (s_identify || s_lamp_on || !s_blink_timer) return;
    int64_t now = esp_timer_get_time();
    if (now - s_last_blink_us < 400000) return; /* átmenetnél sok kis frissítés jön: ne villogjon folyamatosan */
    s_last_blink_us = now;
    s_blinking = true;
    rgb(0, 0, 12);
    esp_timer_start_once(s_blink_timer, 60000);
}

static void app_event_cb(const ChipDeviceEvent *event, intptr_t arg)
{
    switch (event->Type) {
    case chip::DeviceLayer::DeviceEventType::kCommissioningComplete:
        ESP_LOGI(TAG, "párosítás kész");
        led_refresh();
        break;
    case chip::DeviceLayer::DeviceEventType::kCommissioningWindowOpened:
        ESP_LOGI(TAG, "párosítási ablak nyitva");
        led_refresh();
        break;
    case chip::DeviceLayer::DeviceEventType::kThreadConnectivityChange:
        s_thread_up = event->ThreadConnectivityChange.Result == chip::DeviceLayer::kConnectivity_Established;
        ESP_LOGI(TAG, "Thread: %s", s_thread_up ? "kapcsolódva" : "megszakadt");
        led_refresh();
        break;
    case chip::DeviceLayer::DeviceEventType::kFabricRemoved:
        if (chip::Server::GetInstance().GetFabricTable().FabricCount() == 0) {
            auto &cw = chip::Server::GetInstance().GetCommissioningWindowManager();
            if (!cw.IsCommissioningWindowOpen())
                cw.OpenBasicCommissioningWindow(chip::System::Clock::Seconds16(300),
                                                chip::CommissioningWindowAdvertisement::kDnssdOnly);
        }
        led_refresh();
        break;
    case chip::DeviceLayer::DeviceEventType::kServerReady: led_refresh(); break;
    default: break;
    }
}

static esp_err_t app_identification_cb(identification::callback_type_t type, uint16_t endpoint_id, uint8_t effect_id,
                                       uint8_t effect_variant, void *priv_data)
{
    s_identify = type == identification::START;
    if (s_identify)
        rgb(40, 40, 40);
    else
        led_show();
    return ESP_OK;
}

static esp_err_t app_attribute_update_cb(attribute::callback_type_t type, uint16_t endpoint_id, uint32_t cluster_id,
                                         uint32_t attribute_id, esp_matter_attr_val_t *val, void *priv_data)
{
    if (type == attribute::PRE_UPDATE) return mb_attribute_update(endpoint_id, cluster_id, attribute_id, val);
    return ESP_OK;
}

/* D132: „a HA elérhető” = van Thread, és legalább egy élő előfizetés (a HA mindig feliratkozik) */
static void ha_watch_task(void *arg)
{
    int last = -1; /* az első állapotot mindig kiírja (a vz_bridge alapból „elérhető”-vel indul) */
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        size_t subs = 0;
        {
            lock::ScopedChipStackLock lk(portMAX_DELAY);
            subs = chip::app::InteractionModelEngine::GetInstance()->GetNumActiveReadHandlers(
                chip::app::ReadHandler::InteractionType::Subscribe);
        }
        bool online = s_thread_up && subs > 0;
        if ((int)online != last) {
            ESP_LOGI(TAG, "HA %s (előfizetések: %u) – helyi szabályok %s", online ? "elérhető" : "NEM elérhető",
                     (unsigned)subs, online ? "ki" : "BE");
            vzt_set_ha_online(online);
            last = online;
        }
    }
}

extern "C" void app_main()
{
    nvs_flash_init();
    esp_log_level_set("esp_matter_attribute", ESP_LOG_WARN);

    vh_rgb_init();
    s_rgb_mux = xSemaphoreCreateMutex();
    esp_timer_create_args_t ta = {};
    ta.callback = blink_end;
    ta.name = "blink";
    esp_timer_create(&ta, &s_blink_timer);
    led_set(0, 0, 40);
    vh_post_t p;
    vh_result_t r = vh_post_run(&p); /* a CAN-t self-test után leállítja; a vzt újraindítja */
    vh_post_print(&p);
    s_post_fail = p.vbus == VH_FAIL || p.vin == VH_FAIL; /* a W5500 és a CAN v1-ben nem kötelező */
    if (s_post_fail) led_set(40, 0, 0);
    (void)r;

    node::config_t node_config;
    node_t *node = node::create(&node_config, app_attribute_update_cb, app_identification_cb);
    if (!node) {
        ESP_LOGE(TAG, "a Matter-node nem jött létre");
        return;
    }
    if (mb_init(node) != ESP_OK) ESP_LOGE(TAG, "a híd nem indult");

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
    esp_openthread_platform_config_t config = {
        .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
        .host_config = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
        .port_config = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
    };
    set_openthread_platform_config(&config);
#endif

    esp_err_t err = esp_matter::start(app_event_cb);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "a Matter nem indult: %d", err);
        return;
    }
    mb_started();
    vzt_start();
    xTaskCreate(ha_watch_task, "ha", 3072, NULL, 1, NULL); /* mint a Matter-feladat: nem sürgős */

#if CONFIG_ENABLE_CHIP_SHELL
    esp_matter::console::diagnostics_register_commands();
    esp_matter::console::attribute_register_commands(); /* matter esp attribute set|get – teszt HA nélkül */
    esp_matter::console::init(); /* itt jön létre az esp_console – a saját parancsok csak utána vehetők fel */
    console_register();
#endif
}
