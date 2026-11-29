/*
 * Relémodul – alkalmazás: mp_node + regiszterek + RPDO1/TPDO1 a relay_engine-hez kötve (hardverfüggetlen).
 *
 *   CAN-keret be  → relay_app_rx()
 *   1 ms-onként   → relay_app_tick()   (a kimenet változásakor hw.set_outputs(maszk) – ULN2803A, PB12–15)
 *   ADC           → relay_app_set_vin() (a tekercsfeszültség figyeléséhez; PB1)
 */
#ifndef RELAY_APP_H
#define RELAY_APP_H

#include "mp_node.h"
#include "relay_engine.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RELAY_APP_FW_MAJOR 0
#define RELAY_APP_FW_MINOR 1
/* a tekercs biztos meghúzásához (a névleges ~75 %-a) */
#define RELAY_APP_MIN_COIL_MV_24V 18000u
#define RELAY_APP_MIN_COIL_MV_12V 9000u

typedef struct {
    void *ctx;
    bool (*can_send)(void *ctx, const mp_frame_t *f);
    void (*set_outputs)(void *ctx, uint8_t mask);
    void (*identify)(void *ctx, uint8_t seconds);
    void (*reset)(void *ctx);
    void (*enter_bootloader)(void *ctx);
} relay_app_hw_t;

typedef struct {
    relay_app_hw_t hw;
    mp_node_t node;
    relay_engine_t eng;
    uint16_t vin_mv, vbus_mv;
    int16_t temp, mcu_temp;
    uint16_t can_errors, can_busoff;

    uint32_t last_tick_ms, uptime_ms;
    uint8_t last_out;
    bool out_valid;
    mp_relay_status_t last_status;
    bool status_sent;
} relay_app_t;

/* hw_type: MP_HW_TYPE_RELAY_24V vagy MP_HW_TYPE_RELAY_12V (a HW-ID osztóból) */
void relay_app_init(relay_app_t *a, const uint8_t uid[12], uint8_t hw_type, uint8_t hw_rev, uint32_t now_ms);
void relay_app_rx(relay_app_t *a, const mp_frame_t *f, uint32_t now_ms);
void relay_app_tick(relay_app_t *a, uint32_t now_ms);
void relay_app_set_vin(relay_app_t *a, uint16_t vin_mv);

#ifdef __cplusplus
}
#endif

#endif /* RELAY_APP_H */
