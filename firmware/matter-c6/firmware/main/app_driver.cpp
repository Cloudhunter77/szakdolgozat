/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.

   ModuNode: CCT LED-szalag driver (D16).
   - Két LEDC PWM csatorna: meleg (GPIO20) és hideg (GPIO21), 1 kHz.
   - Keverés maximális fényerővel: a skála közepén mindkét csatorna 100 %.
   - Gamma 2,2, bekapcsolva legalább CCT_MIN_DUTY kitöltés, CCT_MAX_SUM korlát, 0,5 s lágy átmenet.
   - BOOT gomb: 1× ki/be, 2× meleg → semleges → hideg.
*/

#include <esp_log.h>
#include <esp_timer.h>
#include <driver/ledc.h>
#include <freertos/FreeRTOS.h>
#include <math.h>

#include <esp_matter.h>
#include "bsp/esp-bsp.h"

#include <app_priv.h>
#include <common_macros.h>

using namespace chip::app::Clusters;
using namespace esp_matter;

static const char *TAG = "app_driver";
extern uint16_t light_endpoint_id;

#define CCT_LEDC_MODE LEDC_LOW_SPEED_MODE
#define CCT_LEDC_TIMER LEDC_TIMER_0
#define LEDC_CH_WARM LEDC_CHANNEL_0
#define LEDC_CH_COLD LEDC_CHANNEL_1
#define DUTY_MAX ((1 << CCT_PWM_RES_BITS) - 1)
#define FADE_TICK_MS 10
#define FADE_TICKS (CCT_TRANSITION_MS / FADE_TICK_MS)

/* Logikai állapot: level 0..1 (0 = ki), warmth 0..1 (0 = hideg, 1 = meleg).
 * A Matter taskból jön a cél, a fade timer viszi oda a jelenlegit. */
typedef struct {
    bool on;
    float level;        // CurrentLevel / 254
    float warmth;       // a mired értékből
} cct_target_t;

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static cct_target_t s_target = { false, 1.0f, 0.5f };
static float s_cur_level = 0.0f;    // effektív fényerő (on ? level : 0)
static float s_cur_warmth = 0.5f;
static int s_ticks_left = 0;
static uint32_t s_last_warm = UINT32_MAX, s_last_cold = UINT32_MAX;

static float mireds_to_warmth(uint16_t mireds)
{
    if (mireds < CCT_MIREDS_COLD) {
        mireds = CCT_MIREDS_COLD;
    } else if (mireds > CCT_MIREDS_WARM) {
        mireds = CCT_MIREDS_WARM;
    }
    return (float)(mireds - CCT_MIREDS_COLD) / (float)(CCT_MIREDS_WARM - CCT_MIREDS_COLD);
}

/* Fényerő + színhőmérséklet → a két csatorna kitöltése, és kiírás a LEDC-be */
static void apply_output(float level, float warmth)
{
    float g = 0.0f;
    if (level > 0.0005f) {
        g = CCT_MIN_DUTY + (1.0f - CCT_MIN_DUTY) * powf(level, CCT_GAMMA);
    }
    float dw = g * fminf(1.0f, 2.0f * warmth);
    float dc = g * fminf(1.0f, 2.0f * (1.0f - warmth));
    float sum = dw + dc;
    if (sum > CCT_MAX_SUM) {
        dw *= CCT_MAX_SUM / sum;
        dc *= CCT_MAX_SUM / sum;
    }

    uint32_t warm = (uint32_t)lroundf(dw * DUTY_MAX);
    uint32_t cold = (uint32_t)lroundf(dc * DUTY_MAX);
    if (warm != s_last_warm) {
        ledc_set_duty(CCT_LEDC_MODE, LEDC_CH_WARM, warm);
        ledc_update_duty(CCT_LEDC_MODE, LEDC_CH_WARM);
        s_last_warm = warm;
    }
    if (cold != s_last_cold) {
        ledc_set_duty(CCT_LEDC_MODE, LEDC_CH_COLD, cold);
        ledc_update_duty(CCT_LEDC_MODE, LEDC_CH_COLD);
        s_last_cold = cold;
    }
}

/* 10 ms-onként: a jelenlegi érték lineárisan a cél felé, pontosan CCT_TRANSITION_MS alatt ér oda */
static void fade_tick_cb(void *arg)
{
    float level, warmth;
    taskENTER_CRITICAL(&s_lock);
    if (s_ticks_left <= 0) {
        taskEXIT_CRITICAL(&s_lock);
        return;
    }
    float target_level = s_target.on ? s_target.level : 0.0f;
    s_cur_level += (target_level - s_cur_level) / s_ticks_left;
    s_cur_warmth += (s_target.warmth - s_cur_warmth) / s_ticks_left;
    s_ticks_left--;
    level = s_cur_level;
    warmth = s_cur_warmth;
    taskEXIT_CRITICAL(&s_lock);

    apply_output(level, warmth);
}

static void start_fade()
{
    s_ticks_left = FADE_TICKS;
}

static esp_err_t app_driver_light_set_power(esp_matter_attr_val_t *val)
{
    ESP_LOGI(TAG, "CCT power: %d", val->val.b);
    taskENTER_CRITICAL(&s_lock);
    s_target.on = val->val.b;
    start_fade();
    taskEXIT_CRITICAL(&s_lock);
    return ESP_OK;
}

static esp_err_t app_driver_light_set_brightness(esp_matter_attr_val_t *val)
{
    ESP_LOGI(TAG, "CCT level: %u", val->val.u8);
    taskENTER_CRITICAL(&s_lock);
    s_target.level = (float)val->val.u8 / MATTER_BRIGHTNESS;
    start_fade();
    taskEXIT_CRITICAL(&s_lock);
    return ESP_OK;
}

static esp_err_t app_driver_light_set_temperature(esp_matter_attr_val_t *val)
{
    ESP_LOGI(TAG, "CCT temperature: %u mireds (%u K)", val->val.u16, val->val.u16 ? 1000000 / val->val.u16 : 0);
    taskENTER_CRITICAL(&s_lock);
    s_target.warmth = mireds_to_warmth(val->val.u16);
    start_fade();
    taskEXIT_CRITICAL(&s_lock);
    return ESP_OK;
}

/* BOOT 1×: ki/be */
static void app_driver_button_toggle_cb(void *arg, void *data)
{
    ESP_LOGI(TAG, "Toggle button pressed");
    uint16_t endpoint_id = light_endpoint_id;
    uint32_t cluster_id = OnOff::Id;
    uint32_t attribute_id = OnOff::Attributes::OnOff::Id;

    attribute_t *attribute = attribute::get(endpoint_id, cluster_id, attribute_id);

    esp_matter_attr_val_t val;
    attribute::get_val(attribute, &val);
    val.val.b = !val.val.b;
    attribute::update(endpoint_id, cluster_id, attribute_id, &val);
}

/* BOOT 2×: meleg → semleges → hideg → meleg …; ha ki volt kapcsolva, be is kapcsol */
static void app_driver_button_cycle_cb(void *arg, void *data)
{
    uint16_t endpoint_id = light_endpoint_id;
    attribute_t *attribute = attribute::get(endpoint_id, ColorControl::Id,
                                            ColorControl::Attributes::ColorTemperatureMireds::Id);
    esp_matter_attr_val_t val;
    attribute::get_val(attribute, &val);

    uint16_t mireds = val.val.u16;
    if (mireds >= (CCT_MIREDS_WARM + CCT_MIREDS_NEUTRAL) / 2) {
        mireds = CCT_MIREDS_NEUTRAL;
    } else if (mireds >= (CCT_MIREDS_NEUTRAL + CCT_MIREDS_COLD) / 2) {
        mireds = CCT_MIREDS_COLD;
    } else {
        mireds = CCT_MIREDS_WARM;
    }
    ESP_LOGI(TAG, "Cycle button pressed -> %u mireds", mireds);
    val.val.u16 = mireds;
    attribute::update(endpoint_id, ColorControl::Id, ColorControl::Attributes::ColorTemperatureMireds::Id, &val);

    attribute = attribute::get(endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id);
    attribute::get_val(attribute, &val);
    if (!val.val.b) {
        val.val.b = true;
        attribute::update(endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id, &val);
    }
}

esp_err_t app_driver_attribute_update(app_driver_handle_t driver_handle, uint16_t endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val)
{
    esp_err_t err = ESP_OK;
    if (endpoint_id == light_endpoint_id) {
        if (cluster_id == OnOff::Id) {
            if (attribute_id == OnOff::Attributes::OnOff::Id) {
                err = app_driver_light_set_power(val);
            }
        } else if (cluster_id == LevelControl::Id) {
            if (attribute_id == LevelControl::Attributes::CurrentLevel::Id) {
                err = app_driver_light_set_brightness(val);
            }
        } else if (cluster_id == ColorControl::Id) {
            if (attribute_id == ColorControl::Attributes::ColorTemperatureMireds::Id) {
                err = app_driver_light_set_temperature(val);
            }
        }
    }
    return err;
}

esp_err_t app_driver_light_set_defaults(uint16_t endpoint_id)
{
    esp_err_t err = ESP_OK;
    esp_matter_attr_val_t val;

    attribute_t *attribute = attribute::get(endpoint_id, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id);
    attribute::get_val(attribute, &val);
    err |= app_driver_light_set_brightness(&val);

    attribute = attribute::get(endpoint_id, ColorControl::Id, ColorControl::Attributes::ColorTemperatureMireds::Id);
    attribute::get_val(attribute, &val);
    err |= app_driver_light_set_temperature(&val);

    /* A StartUpOnOff-ot itt magunk alkalmazzuk: a Matter on-off szerver csak később, a CHIP taskban írja át
     * az OnOff-ot, addig a mentett (pl. BE) állapot egy pillanatra felvillantaná a szalagot. */
    attribute = attribute::get(endpoint_id, OnOff::Id, OnOff::Attributes::OnOff::Id);
    attribute::get_val(attribute, &val);
    bool on = val.val.b;
    attribute = attribute::get(endpoint_id, OnOff::Id, OnOff::Attributes::StartUpOnOff::Id);
    if (attribute) {
        esp_matter_attr_val_t startup;
        attribute::get_val(attribute, &startup);
        switch (startup.val.u8) {
        case (uint8_t)OnOff::StartUpOnOffEnum::kOff:
            on = false;
            break;
        case (uint8_t)OnOff::StartUpOnOffEnum::kOn:
            on = true;
            break;
        case (uint8_t)OnOff::StartUpOnOffEnum::kToggle:
            on = !on;
            break;
        default:    // null: a mentett állapot marad
            break;
        }
    }
    val.val.b = on;
    err |= app_driver_light_set_power(&val);

    return err;
}

app_driver_handle_t app_driver_light_init()
{
    ledc_timer_config_t timer_config = {};
    timer_config.speed_mode = CCT_LEDC_MODE;
    timer_config.duty_resolution = (ledc_timer_bit_t)CCT_PWM_RES_BITS;
    timer_config.timer_num = CCT_LEDC_TIMER;
    timer_config.freq_hz = CCT_PWM_FREQ_HZ;
    timer_config.clk_cfg = LEDC_AUTO_CLK;
    ESP_ERROR_CHECK(ledc_timer_config(&timer_config));

    /* Mindkét csatorna 0 % kitöltéssel indul → a szalag bootkor biztosan KI */
    const int gpios[2] = { CCT_WARM_GPIO, CCT_COLD_GPIO };
    const ledc_channel_t channels[2] = { LEDC_CH_WARM, LEDC_CH_COLD };
    for (int i = 0; i < 2; i++) {
        ledc_channel_config_t ch = {};
        ch.gpio_num = gpios[i];
        ch.speed_mode = CCT_LEDC_MODE;
        ch.channel = channels[i];
        ch.timer_sel = CCT_LEDC_TIMER;
        ch.duty = 0;
        ch.hpoint = 0;
        ESP_ERROR_CHECK(ledc_channel_config(&ch));
    }
    s_last_warm = 0;
    s_last_cold = 0;

    const esp_timer_create_args_t args = {
        .callback = fade_tick_cb,
        .arg = nullptr,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "cct_fade",
        .skip_unhandled_events = true,
    };
    esp_timer_handle_t timer;
    ESP_ERROR_CHECK(esp_timer_create(&args, &timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(timer, FADE_TICK_MS * 1000));

    ESP_LOGI(TAG, "CCT driver: warm GPIO%d, cold GPIO%d, %d Hz, %d bit", CCT_WARM_GPIO, CCT_COLD_GPIO,
             CCT_PWM_FREQ_HZ, CCT_PWM_RES_BITS);
    /* A priv_data nem lehet NULL – a driver statikus állapotot használ, ez csak egy jelölő */
    return (app_driver_handle_t)&s_target;
}

app_driver_handle_t app_driver_button_init()
{
    /* Initialize button */
    button_handle_t btns[BSP_BUTTON_NUM];
    ESP_ERROR_CHECK(bsp_iot_button_create(btns, NULL, BSP_BUTTON_NUM));
    ESP_ERROR_CHECK(iot_button_register_cb(btns[0], BUTTON_SINGLE_CLICK, NULL, app_driver_button_toggle_cb, NULL));
    ESP_ERROR_CHECK(iot_button_register_cb(btns[0], BUTTON_DOUBLE_CLICK, NULL, app_driver_button_cycle_cb, NULL));

    return (app_driver_handle_t)btns[0];
}
