/*
 * Vezérlő – a bemeneti modul éleiből „jelentés” (D131) és helyi szabályok (D132). JAVASLAT.
 *
 * Nyomógomb (a Matter Generic Switch eseményei szerint):
 *   lenyomás → PRESS; 500 ms-nál tovább nyomva → LONG_PRESS; felengedés → SHORT_RELEASE / LONG_RELEASE;
 *   rövid nyomások után 350 ms szünet → MULTI_COMPLETE(darab) – 1 = rövid, 2 = dupla nyomás.
 *   A nyomás hosszát a modul időbélyegeiből számolja (nem a busz késéséből).
 * Kapcsoló, ajtó, mozgás: ON / OFF.
 *
 * Helyi szabályok (D132) – akkor futnak, ha a HA nem elérhető:
 *   „3.0:short=toggle:5.1”  = a 3-as modul IN0-jának rövid nyomása → az 5-ös modul 1. lámpája (LED) vagy
 *   K1 relé (relémodul) ki/be. Feltétel: short, double, long, on, off; művelet: toggle, on, off.
 */
#ifndef VZ_INPUT_H
#define VZ_INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mp_input.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VZ_LONG_MS 500u
#define VZ_MULTI_MS 350u
#define VZ_MAX_RULES 16

typedef enum {
    VZ_G_PRESS = 0,
    VZ_G_LONG_PRESS,
    VZ_G_SHORT_RELEASE,
    VZ_G_LONG_RELEASE,
    VZ_G_MULTI_COMPLETE,
    VZ_G_ON,
    VZ_G_OFF,
} vz_gesture_t;

typedef struct {
    bool pressed;
    bool long_sent;
    uint8_t count;
    uint32_t press_ms;   /* a vezérlő ideje a lenyomáskor */
    uint16_t press_mt;   /* a modul időbélyege a lenyomáskor */
    uint32_t release_ms;
} vz_btn_t;

typedef struct {
    vz_btn_t b[MP_INPUT_COUNT];
    uint8_t state;   /* utolsó ismert állapot (bit0 = IN0) */
    uint8_t last_seq;
    bool seq_valid;
    uint16_t lost;   /* kimaradt élek (sorszám-ugrás) */
} vz_input_state_t;

typedef void (*vz_gesture_cb)(void *ctx, uint8_t input, vz_gesture_t g, uint8_t count);

/* type[]: vz_in_type_t bemenetenként (vz_config.h) */
void vz_input_edge(vz_input_state_t *s, const uint8_t *type, const mp_input_edge_t *e, uint32_t now_ms,
                   vz_gesture_cb cb, void *ctx);
void vz_input_tick(vz_input_state_t *s, const uint8_t *type, uint32_t now_ms, vz_gesture_cb cb, void *ctx);

/* ---- helyi szabályok ---- */
typedef enum { VZ_TRIG_SHORT = 0, VZ_TRIG_DOUBLE, VZ_TRIG_LONG, VZ_TRIG_ON, VZ_TRIG_OFF } vz_trigger_t;
typedef enum { VZ_ACT_TOGGLE = 0, VZ_ACT_ON, VZ_ACT_OFF } vz_action_t;

typedef struct {
    uint8_t in_node, input, trigger;
    uint8_t action, out_node, out_index; /* out_index: 1-től (lámpa / K-szám) */
} vz_rule_t;

int vz_rules_parse(const char *text, vz_rule_t *rules, uint8_t max, uint8_t *count, char *err, size_t errlen);
/* igaz, ha a gesztus kiváltja a feltételt */
bool vz_rule_matches(const vz_rule_t *r, uint8_t node, uint8_t input, vz_gesture_t g, uint8_t count);

#ifdef __cplusplus
}
#endif

#endif /* VZ_INPUT_H */
