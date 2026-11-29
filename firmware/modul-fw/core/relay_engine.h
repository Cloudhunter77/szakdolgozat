/*
 * Relémodul – a kimenetek logikája (hardverfüggetlen; D22, D128, D131).
 *
 *   - beállítás nélkül minden KI (D128);
 *   - reteszelt pár (K1–K2, K3–K4): soha nincs egyszerre BE; irányváltáskor előbb KI, holtidő, aztán BE;
 *     ha egy parancs mindkettőt BE kéri, a pár marad, ahogy volt (MP_RELAY_F_INTERLOCK);
 *   - leghosszabb BE-idő reléként (MP_REG_RELAY_MAX_ON) és parancsonként (impulzus, RPDO1 BE-idő):
 *     lejártakor a relé KI, a kért állapot is (MP_RELAY_F_TIMEOUT) – a vezérlő kiesésekor is;
 *   - a vezérlő kiesésekor a többi állapot marad (D22).
 * relay_tick() 1 ms-onként; a kimenetet a relay_outputs() adja (bit0 = K1).
 */
#ifndef RELAY_ENGINE_H
#define RELAY_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "mp_relay.h"

#ifdef __cplusplus
extern "C" {
#endif

#define RELAY_N MP_RELAY_COUNT
#define RELAY_DEFAULT_DEADTIME_MS 500u

typedef struct {
    bool configured;
    uint8_t interlock;   /* bit0: K1–K2, bit1: K3–K4 */
    uint16_t deadtime_ms;
    uint32_t max_on_ms[RELAY_N];

    uint8_t out;  /* tényleges kimenet */
    uint8_t req;  /* kért állapot */
    uint8_t flags; /* MP_RELAY_F_TIMEOUT / INTERLOCK: a következő parancsig; WAITING, NO_COIL_V: élő */
    uint32_t on_ms[RELAY_N];
    uint32_t pulse_ms[RELAY_N]; /* a parancs BE-ideje (0 = nincs) */
    uint32_t wait_ms[RELAY_N / 2]; /* páronként: hátralévő holtidő */
    uint32_t switches[RELAY_N];
} relay_engine_t;

void relay_init(relay_engine_t *e);
void relay_cmd(relay_engine_t *e, const mp_relay_cmd_t *c);
void relay_tick(relay_engine_t *e, uint32_t dt_ms);
void relay_coil_voltage_ok(relay_engine_t *e, bool ok);
static inline uint8_t relay_outputs(const relay_engine_t *e) { return e->out; }
void relay_get_status(const relay_engine_t *e, mp_relay_status_t *s);

#ifdef __cplusplus
}
#endif

#endif /* RELAY_ENGINE_H */
