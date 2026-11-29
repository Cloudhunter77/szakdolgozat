/*
 * Bemeneti modul – pergésmentesítés és élek (hardverfüggetlen; D131).
 *
 * input_sample() 1 ms-onként a 7 bemenet nyers szintjével (bit0 = IN0, a lábon mért, invertálás előtt).
 * Egy bemenet új állapota akkor érvényes, ha a debounce ideig folyamatosan ugyanaz → él a sorba (időbélyeggel).
 * Analóg módban input_analog() adja a feszültséget; ha a legutóbb küldötthöz képest ≥ delta, az is a sorba kerül.
 */
#ifndef INPUT_ENGINE_H
#define INPUT_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "mp_input.h"

#ifdef __cplusplus
extern "C" {
#endif

#define IN_N MP_INPUT_COUNT
#define IN_DEFAULT_DEBOUNCE_MS 30u
#define IN_QUEUE 16u

typedef struct {
    uint8_t is_analog; /* 0 = él, 1 = analóg érték */
    uint8_t input;
    uint8_t state;
    uint16_t mv;
    uint32_t time_ms;
} input_event_t;

typedef struct {
    uint8_t mode[IN_N];      /* MP_IN_MODE_* */
    uint16_t debounce_ms[IN_N];
    uint8_t invert;
    uint16_t analog_delta[IN_N];

    uint8_t stable;          /* invertálás után */
    uint8_t candidate;
    uint16_t cand_ms[IN_N];  /* mióta tart a jelölt eltérés */
    uint16_t analog_mv[IN_N];
    uint16_t analog_sent[IN_N];
    uint32_t edges[IN_N];
    uint32_t now_ms;
    bool primed;             /* az első mintavétel beállította az állapotot (induláskor nincs él) */

    input_event_t q[IN_QUEUE];
    uint8_t qhead, qtail;
    uint16_t overflows;
} input_engine_t;

void input_init(input_engine_t *e);
void input_sample(input_engine_t *e, uint8_t raw, uint32_t dt_ms);
void input_analog(input_engine_t *e, uint8_t input, uint16_t mv);
bool input_pop(input_engine_t *e, input_event_t *ev);
/* az invertálás változásakor az állapot is fordul, él nélkül */
void input_set_invert(input_engine_t *e, uint8_t invert);

#ifdef __cplusplus
}
#endif

#endif /* INPUT_ENGINE_H */
