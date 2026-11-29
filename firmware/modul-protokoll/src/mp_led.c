/* Modul-protokoll – LED-modul keretei (lásd mp_led.h) */
#include "mp_led.h"

#include <math.h>

bool mp_led_encode_cmd(const mp_led_cmd_t *c, uint8_t *data, uint8_t *len)
{
    if (c->count < 1 || c->count > 3 || c->first >= MP_LED_CHANNELS ||
        (unsigned)c->first + c->count > MP_LED_CHANNELS) {
        return false;
    }
    data[0] = (uint8_t)(c->first | ((c->count - 1u) << 3));
    data[1] = c->transition;
    for (uint8_t i = 0; i < c->count; i++) {
        mp_put_u16(&data[2 + 2 * i], c->level[i]);
    }
    *len = (uint8_t)(2u + 2u * c->count);
    return true;
}

bool mp_led_decode_cmd(const uint8_t *data, uint8_t len, mp_led_cmd_t *c)
{
    if (len < 4) {
        return false;
    }
    if (data[0] & 0xE0u) {
        return false; /* fenntartott bitek */
    }
    c->first = data[0] & 0x07u;
    c->count = (uint8_t)(((data[0] >> 3) & 0x03u) + 1u);
    c->transition = data[1];
    if (c->count > 3 || len != 2u + 2u * c->count || (unsigned)c->first + c->count > MP_LED_CHANNELS) {
        return false;
    }
    for (uint8_t i = 0; i < 3; i++) {
        c->level[i] = i < c->count ? mp_get_u16(&data[2 + 2 * i]) : 0;
    }
    return true;
}

void mp_led_encode_status(const mp_led_status_t *s, uint8_t *data, uint8_t *len)
{
    for (uint8_t i = 0; i < MP_LED_CHANNELS; i++) {
        data[i] = s->ch[i];
    }
    data[6] = s->flags;
    *len = 7;
}

bool mp_led_decode_status(const uint8_t *data, uint8_t len, mp_led_status_t *s)
{
    if (len != 7) {
        return false;
    }
    for (uint8_t i = 0; i < MP_LED_CHANNELS; i++) {
        s->ch[i] = data[i];
    }
    s->flags = data[6];
    return true;
}

void mp_led_encode_meas(const mp_led_meas_t *m, uint8_t *data, uint8_t *len)
{
    mp_put_u16(&data[0], m->current_ma);
    mp_put_u16(&data[2], m->rail_mv);
    mp_put_u16(&data[4], m->vin_mv);
    mp_put_u16(&data[6], (uint16_t)m->temp);
    *len = 8;
}

bool mp_led_decode_meas(const uint8_t *data, uint8_t len, mp_led_meas_t *m)
{
    if (len != 8) {
        return false;
    }
    m->current_ma = mp_get_u16(&data[0]);
    m->rail_mv = mp_get_u16(&data[2]);
    m->vin_mv = mp_get_u16(&data[4]);
    m->temp = (int16_t)mp_get_u16(&data[6]);
    return true;
}

float mp_led_p_to_light(float p)
{
    if (p <= 0.0f) return 0.0f;
    if (p >= 1.0f) return 1.0f;
    float L = 100.0f * p;
    if (L <= 8.0f) return L / 903.3f;
    float t = (L + 16.0f) / 116.0f;
    return t * t * t;
}

float mp_led_light_to_p(float y)
{
    if (y <= 0.0f) return 0.0f;
    if (y >= 1.0f) return 1.0f;
    float L = y <= 0.008856f ? 903.3f * y : 116.0f * cbrtf(y) - 16.0f;
    return L / 100.0f;
}

uint16_t mp_led_light_to_u16(float y)
{
    if (y <= 0.0f) return 0;
    float x = mp_led_light_to_p(y) * 65535.0f + 0.5f;
    if (x >= 65535.0f) return 65535u;
    return x < 1.0f ? 1u : (uint16_t)x;
}
