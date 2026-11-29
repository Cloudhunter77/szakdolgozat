/*
 * LED-modul – alkalmazás: a modul-protokoll (mp_node) és a LED-motor (led_engine) összekötése.
 * Hardverfüggetlen; a hardvert a led_app_hw_t callbackjei és a led_app_set_*() hívások adják.
 *
 *   CAN-keret be       → led_app_rx()
 *   1 ms-onként        → led_app_tick()        (protokoll, átmenetek, állapot- és mérés-üzenetek)
 *   PWM DMA-félpuffer  → led_fill(&app.eng, …) (közvetlenül a motorból)
 *   break-megszakítás  → led_app_on_break()    (csak jelzőt állít, a többit a tick végzi)
 *   ADC (pl. 100 Hz)   → led_app_set_meas(), led_app_set_drains()
 *   önteszt-mérés kész → led_selftest_result(&app.eng, …)
 */
#ifndef LED_APP_H
#define LED_APP_H

#include "led_engine.h"
#include "mp_node.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LED_APP_FW_MAJOR 0
#define LED_APP_FW_MINOR 1

#define LED_APP_DEFAULT_LIMIT_MA 15000u /* D99 */
#define LED_APP_DEFAULT_TRIP_MA 18000u  /* a hardveres küszöb alapból (≥ a korlát, < F201 20 A) */
#define LED_APP_MAX_TRIP_MA 25000u
#define LED_APP_MAX_CH_MA 10000u /* 10 A/csatorna (D43) */

typedef struct {
    void *ctx;
    bool (*can_send)(void *ctx, const mp_frame_t *f);
    void (*set_trip_ma)(void *ctx, uint16_t ma); /* DAC-küszöb a COMP2-nek (D53) */
    void (*rearm)(void *ctx);                    /* a break után a PWM újraengedélyezése (MOE) */
    void (*identify)(void *ctx, uint8_t seconds); /* a modul állapot-LED-je villog (0 = vége) */
    void (*reset)(void *ctx);
    void (*enter_bootloader)(void *ctx);
} led_app_hw_t;

typedef struct {
    led_app_hw_t hw;
    mp_node_t node;
    led_engine_t eng;

    /* mérések (a hardverréteg frissíti) */
    mp_led_meas_t meas;
    uint16_t vbus_mv;
    int16_t mcu_temp;
    uint16_t can_errors, can_busoff;

    /* regiszterek, amelyek nem a motorban vannak */
    uint16_t trip_ma;

    /* belső */
    uint32_t last_tick_ms;
    uint32_t uptime_ms;
    uint32_t next_meas_ms;
    mp_led_status_t last_status;
    bool status_sent;
    bool was_on;
    volatile bool break_flag;
} led_app_t;

void led_app_init(led_app_t *a, const uint8_t uid[12], uint8_t hw_rev, uint16_t pwm_full, uint32_t now_ms);
void led_app_rx(led_app_t *a, const mp_frame_t *f, uint32_t now_ms);
void led_app_tick(led_app_t *a, uint32_t now_ms);

static inline void led_app_on_break(led_app_t *a) { a->break_flag = true; }
void led_app_set_meas(led_app_t *a, const mp_led_meas_t *m); /* az áramot a korláthoz is továbbadja */
void led_app_set_drains(led_app_t *a, const uint16_t drain_mv[LED_CH]);

#ifdef __cplusplus
}
#endif

#endif /* LED_APP_H */
