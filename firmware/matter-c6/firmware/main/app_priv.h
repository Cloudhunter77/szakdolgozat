/*
   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.

   ModuNode: CCT LED-szalag (D16) – meleg + hideg fehér két PWM csatornán.
*/

#pragma once

#include <esp_err.h>
#include <esp_matter.h>

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
#include "esp_openthread_types.h"
#endif

/** Lábak (próbanyák, D15/D16 – nem végleges) */
#define CCT_WARM_GPIO 20        // meleg fehér (3000 K) csatorna
#define CCT_COLD_GPIO 21        // hideg fehér (6000 K) csatorna
#define STATUS_LED_GPIO 8       // a board WS2812 RGB LED-je, állapotjelző

/** PWM: a próbanyák NPN + FDP2532 fokozata legfeljebb ~1 kHz-et bír (D15) */
#define CCT_PWM_FREQ_HZ 1000
#define CCT_PWM_RES_BITS 13

/** A szalag színhőmérséklet-tartománya mired-ben (mired = 1 000 000 / K) */
#define CCT_MIREDS_COLD 167     // 6000 K
#define CCT_MIREDS_WARM 333     // 3000 K
#define CCT_MIREDS_NEUTRAL 250  // 4000 K – itt mindkét csatorna 100 %

/** Fényerő: gamma korrekció, bekapcsolva legalább ennyi kitöltés */
#define CCT_GAMMA 2.2f
#define CCT_MIN_DUTY 0.005f     // 0,5 % = 5 µs 1 kHz-en; a próbanyák FET-je kb. ennyitől kezd nyitni

/** A két csatorna együttes kitöltésének felső határa (2.0 = nincs korlát, mindkettő mehet 100 %-on).
 *  Ha a szalag 16 W/m-e színenként értendő, a 18 m-es szalaghoz 1.0 kell, különben a 15 A-es táp kevés. */
#define CCT_MAX_SUM 2.0f

/** Lágy átmenet minden változásnál */
#define CCT_TRANSITION_MS 500

/** Matter alapértékek */
#define MATTER_BRIGHTNESS 254
#define DEFAULT_POWER false
#define DEFAULT_BRIGHTNESS 254

typedef void *app_driver_handle_t;

/** Initialize the CCT LED driver (LEDC PWM on the two channels, output 0 % at start). */
app_driver_handle_t app_driver_light_init();

/** Initialize the button driver (BOOT: 1× ki/be, 2× színhőmérséklet léptetés). */
app_driver_handle_t app_driver_button_init();

/** Driver Update
 *
 * This API should be called to update the driver for the attribute being updated.
 * This is usually called from the common `app_attribute_update_cb()`.
 */
esp_err_t app_driver_attribute_update(app_driver_handle_t driver_handle, uint16_t endpoint_id, uint32_t cluster_id,
                                      uint32_t attribute_id, esp_matter_attr_val_t *val);

/** Set defaults for light driver from the created data model (after esp_matter::start). */
esp_err_t app_driver_light_set_defaults(uint16_t endpoint_id);

#if CHIP_DEVICE_CONFIG_ENABLE_THREAD
#define ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG()                                           \
    {                                                                                   \
        .radio_mode = RADIO_MODE_NATIVE,                                                \
    }

#define ESP_OPENTHREAD_DEFAULT_HOST_CONFIG()                                            \
    {                                                                                   \
        .host_connection_mode = HOST_CONNECTION_MODE_NONE,                              \
    }

#define ESP_OPENTHREAD_DEFAULT_PORT_CONFIG()                                            \
    {                                                                                   \
        .storage_partition_name = "nvs", .netif_queue_size = 10, .task_queue_size = 10, \
    }
#endif
