/* Relémodul – a kimenetek logikája (lásd relay_engine.h) */
#include "relay_engine.h"

#include <string.h>

void relay_init(relay_engine_t *e)
{
    memset(e, 0, sizeof(*e));
    e->deadtime_ms = RELAY_DEFAULT_DEADTIME_MS;
}

static bool paired(const relay_engine_t *e, uint8_t k) { return (e->interlock >> (k / 2u)) & 1u; }

void relay_cmd(relay_engine_t *e, const mp_relay_cmd_t *c)
{
    e->flags &= (uint8_t)~(MP_RELAY_F_TIMEOUT | MP_RELAY_F_INTERLOCK);
    uint8_t req = (uint8_t)((e->req & ~c->mask) | (c->values & c->mask));
    for (uint8_t p = 0; p < RELAY_N / 2u; p++) {
        uint8_t pm = (uint8_t)(3u << (2u * p));
        if (!((e->interlock >> p) & 1u) || (req & pm) != pm) continue;
        /* mindkettőt BE kérnék: ha a parancs csak az egyiket érintette, az nyer (irányváltás); ha mindkettőt,
         * a pár marad a régi kért állapotában */
        if ((c->mask & c->values & pm) == pm) {
            req = (uint8_t)((req & ~pm) | (e->req & pm));
            e->flags |= MP_RELAY_F_INTERLOCK;
        } else {
            req = (uint8_t)((req & ~pm) | (c->values & c->mask & pm));
        }
    }
    for (uint8_t k = 0; k < RELAY_N; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if ((c->mask & bit) && (req & bit)) {
            e->pulse_ms[k] = (uint32_t)c->on_time_ds * 100u; /* új BE-parancs: új impulzusidő (0 = nincs) */
            if (e->out & bit) e->on_ms[k] = 0;            /* újraindítja a számlálót */
        }
    }
    e->req = req;
}

void relay_tick(relay_engine_t *e, uint32_t dt_ms)
{
    /* időkorlátok */
    for (uint8_t k = 0; k < RELAY_N; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if (!(e->out & bit)) continue;
        e->on_ms[k] += dt_ms;
        bool max_hit = e->max_on_ms[k] && e->on_ms[k] >= e->max_on_ms[k];
        bool pulse_hit = e->pulse_ms[k] && e->on_ms[k] >= e->pulse_ms[k];
        if (max_hit || pulse_hit) {
            e->req &= (uint8_t)~bit;
            e->flags |= MP_RELAY_F_TIMEOUT;
        }
    }

    uint8_t want = e->configured ? e->req : 0u;
    uint8_t out = e->out;
    bool waiting = false;
    for (uint8_t k = 0; k < RELAY_N; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if (!paired(e, k)) {
            out = (uint8_t)((out & ~bit) | (want & bit));
        }
    }
    for (uint8_t p = 0; p < RELAY_N / 2u; p++) {
        if (!((e->interlock >> p) & 1u)) continue;
        uint8_t pm = (uint8_t)(3u << (2u * p));
        uint8_t w = want & pm, o = out & pm;
        if (w == pm) {
            /* mindkettő kérve (pl. a reteszelést utólag kapcsolták be): a biztonságos állapot a KI */
            w = 0;
            e->req &= (uint8_t)~pm;
            e->flags |= MP_RELAY_F_INTERLOCK;
        }
        if (w == o) {
            continue;
        }
        if (o && (o & ~w)) {
            /* ami BE van, de nem kell: azonnal KI; ha a másik kell, holtidő */
            out = (uint8_t)(out & ~(o & ~w));
            if (w) e->wait_ms[p] = e->deadtime_ms;
            o = out & pm;
        }
        if (w & ~o) {
            if (e->wait_ms[p] > dt_ms) {
                e->wait_ms[p] -= dt_ms;
                waiting = true;
            } else {
                e->wait_ms[p] = 0;
                if (!o) out |= w; /* a pár üres: BE kapcsolható */
            }
        }
    }

    for (uint8_t k = 0; k < RELAY_N; k++) {
        uint8_t bit = (uint8_t)(1u << k);
        if ((out & bit) && !(e->out & bit)) {
            e->switches[k]++;
            e->on_ms[k] = 0;
        }
        if (!(out & bit)) {
            e->on_ms[k] = 0;
            if (!(e->req & bit)) e->pulse_ms[k] = 0;
        }
    }
    e->out = out;
    e->flags = (uint8_t)((e->flags & ~MP_RELAY_F_WAITING) | (waiting ? MP_RELAY_F_WAITING : 0u));
}

void relay_coil_voltage_ok(relay_engine_t *e, bool ok)
{
    e->flags = (uint8_t)((e->flags & ~MP_RELAY_F_NO_COIL_V) | (ok ? 0u : MP_RELAY_F_NO_COIL_V));
}

void relay_get_status(const relay_engine_t *e, mp_relay_status_t *s)
{
    s->state = e->out;
    s->requested = e->req;
    s->flags = (uint8_t)(e->flags | (e->configured ? MP_RELAY_F_CONFIGURED : 0u));
}
