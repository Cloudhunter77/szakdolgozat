/* Bemeneti modul – pergésmentesítés és élek (lásd input_engine.h) */
#include "input_engine.h"

#include <string.h>

void input_init(input_engine_t *e)
{
    memset(e, 0, sizeof(*e));
    for (uint8_t i = 0; i < IN_N; i++) {
        e->mode[i] = MP_IN_MODE_DIGITAL;
        e->debounce_ms[i] = IN_DEFAULT_DEBOUNCE_MS;
    }
}

static void push(input_engine_t *e, input_event_t ev)
{
    uint8_t next = (uint8_t)((e->qtail + 1u) % IN_QUEUE);
    if (next == e->qhead) {
        e->overflows++; /* a legrégebbi marad – az állapot a következő élben (all) úgyis benne van */
        return;
    }
    e->q[e->qtail] = ev;
    e->qtail = next;
}

bool input_pop(input_engine_t *e, input_event_t *ev)
{
    if (e->qhead == e->qtail) return false;
    *ev = e->q[e->qhead];
    e->qhead = (uint8_t)((e->qhead + 1u) % IN_QUEUE);
    return true;
}

void input_sample(input_engine_t *e, uint8_t raw, uint32_t dt_ms)
{
    e->now_ms += dt_ms;
    uint8_t v = (uint8_t)((raw ^ e->invert) & ((1u << IN_N) - 1u));
    if (!e->primed) {
        e->stable = e->candidate = v;
        e->primed = true;
        return;
    }
    for (uint8_t i = 0; i < IN_N; i++) {
        uint8_t bit = (uint8_t)(1u << i);
        if (e->mode[i] != MP_IN_MODE_DIGITAL) {
            e->cand_ms[i] = 0;
            continue;
        }
        if ((v & bit) == (e->stable & bit)) {
            e->cand_ms[i] = 0; /* pergés: visszaállt, a számláló újraindul */
            continue;
        }
        uint32_t t = (uint32_t)e->cand_ms[i] + dt_ms;
        e->cand_ms[i] = (uint16_t)(t > 0xFFFFu ? 0xFFFFu : t);
        if (e->cand_ms[i] >= e->debounce_ms[i]) {
            e->stable ^= bit;
            e->cand_ms[i] = 0;
            e->edges[i]++;
            /* az él ideje: amikor a jel először váltott (a debounce ideje visszaszámolva) */
            push(e, (input_event_t){.is_analog = 0, .input = i, .state = (e->stable & bit) ? 1u : 0u,
                                    .time_ms = e->now_ms - e->debounce_ms[i]});
        }
    }
}

void input_analog(input_engine_t *e, uint8_t input, uint16_t mv)
{
    if (input >= IN_N || e->mode[input] != MP_IN_MODE_ANALOG) return;
    e->analog_mv[input] = mv;
    uint16_t d = e->analog_delta[input];
    if (!d) return;
    int diff = (int)mv - (int)e->analog_sent[input];
    if (diff < 0) diff = -diff;
    if (diff >= d) {
        e->analog_sent[input] = mv;
        push(e, (input_event_t){.is_analog = 1, .input = input, .mv = mv, .time_ms = e->now_ms});
    }
}

void input_set_invert(input_engine_t *e, uint8_t invert)
{
    uint8_t change = (uint8_t)(e->invert ^ invert);
    e->invert = invert;
    e->stable ^= change;
    e->candidate ^= change;
}
