/*
 * Bemeneti modul – alkalmazás: mp_node + regiszterek + TPDO1 (élek) / TPDO2 (környezet, analóg).
 *
 *   CAN-keret be  → input_app_rx()
 *   1 ms-onként   → input_app_tick(most, nyers bemenetek)   (GPIO-olvasás PA0–PA6, vagy EXTI után)
 *   ADC           → input_app_set_analog(bemenet, mV)
 *   HDC3020       → input_app_set_env(0,01 °C, 0,01 %)      (I²C1, PB8/9 – D100)
 */
#ifndef INPUT_APP_H
#define INPUT_APP_H

#include "input_engine.h"
#include "mp_node.h"

#ifdef __cplusplus
extern "C" {
#endif

#define INPUT_APP_FW_MAJOR 0
#define INPUT_APP_FW_MINOR 1
#define INPUT_APP_DEFAULT_ENV_PERIOD_S 60u

typedef struct {
    void *ctx;
    bool (*can_send)(void *ctx, const mp_frame_t *f);
    void (*identify)(void *ctx, uint8_t seconds);
    void (*reset)(void *ctx);
    void (*enter_bootloader)(void *ctx);
} input_app_hw_t;

typedef struct {
    input_app_hw_t hw;
    mp_node_t node;
    input_engine_t eng;
    bool configured;
    uint16_t env_period_s;
    int16_t env_temp;
    uint16_t env_rh;
    bool env_valid;
    uint16_t vbus_mv;
    int16_t mcu_temp;
    uint16_t can_errors, can_busoff;

    uint32_t last_tick_ms, uptime_ms, next_env_ms;
    uint8_t seq;
    input_event_t pending; /* a TX-sor tele volt: ezt küldjük újra */
    bool has_pending;
} input_app_t;

void input_app_init(input_app_t *a, const uint8_t uid[12], uint8_t hw_rev, uint32_t now_ms);
void input_app_rx(input_app_t *a, const mp_frame_t *f, uint32_t now_ms);
void input_app_tick(input_app_t *a, uint32_t now_ms, uint8_t raw_inputs);
void input_app_set_analog(input_app_t *a, uint8_t input, uint16_t mv);
void input_app_set_env(input_app_t *a, int16_t temp_cdeg, uint16_t rh_cpct);

#ifdef __cplusplus
}
#endif

#endif /* INPUT_APP_H */
