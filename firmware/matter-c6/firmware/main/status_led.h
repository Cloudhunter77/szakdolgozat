/*
 * ModuNode – a board WS2812 RGB LED-je (GPIO8) mint állapotjelző.
 *
 *   kék villog       – párosításra vár (nyitott commissioning ablak)
 *   kék, halvány     – nincs párosítva, az ablak zárva (újraindítás nyitja)
 *   sárga villog     – párosítva, de nincs Thread kapcsolat (bootkor pár mp-ig normális)
 *   zöld, halvány    – a Thread hálón, elérhető
 *   fehér villog     – Identify (a HA „azonosítás” gombja)
 */

#pragma once

#include <esp_err.h>

esp_err_t status_led_init();

/** Az állapot újraszámolása. Csak a CHIP taskból hívd (pl. app_event_cb), mert a Matter stacket kérdezi. */
void status_led_refresh();

/** Identify: on = true villog, amíg false nem jön; effect = rövid (3 s) villogás. */
void status_led_identify(bool on);
void status_led_identify_effect();
