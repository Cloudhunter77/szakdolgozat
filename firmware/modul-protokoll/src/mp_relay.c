/* Modul-protokoll – relémodul keretei (lásd mp_relay.h) */
#include "mp_relay.h"

#define ALL ((1u << MP_RELAY_COUNT) - 1u)

bool mp_relay_encode_cmd(const mp_relay_cmd_t *c, uint8_t *data, uint8_t *len)
{
    if ((c->mask & ~ALL) || (c->values & ~c->mask) || !c->mask) {
        return false;
    }
    data[0] = c->mask;
    data[1] = c->values;
    if (c->on_time_ds) {
        mp_put_u16(&data[2], c->on_time_ds);
        *len = 4;
    } else {
        *len = 2;
    }
    return true;
}

bool mp_relay_decode_cmd(const uint8_t *data, uint8_t len, mp_relay_cmd_t *c)
{
    if (len != 2 && len != 4) {
        return false;
    }
    c->mask = data[0];
    c->values = data[1];
    c->on_time_ds = len == 4 ? mp_get_u16(&data[2]) : 0;
    return c->mask && !(c->mask & ~ALL) && !(c->values & ~c->mask);
}

void mp_relay_encode_status(const mp_relay_status_t *s, uint8_t *data, uint8_t *len)
{
    data[0] = s->state;
    data[1] = s->flags;
    data[2] = s->requested;
    *len = 3;
}

bool mp_relay_decode_status(const uint8_t *data, uint8_t len, mp_relay_status_t *s)
{
    if (len != 3) {
        return false;
    }
    s->state = data[0];
    s->flags = data[1];
    s->requested = data[2];
    return true;
}
