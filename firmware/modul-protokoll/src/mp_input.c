/* Modul-protokoll – bemeneti modul keretei (lásd mp_input.h) */
#include "mp_input.h"

void mp_input_encode_edge(const mp_input_edge_t *e, uint8_t *data, uint8_t *len)
{
    data[0] = e->input;
    data[1] = e->state;
    mp_put_u16(&data[2], e->time);
    data[4] = e->all;
    data[5] = e->seq;
    *len = 6;
}

bool mp_input_decode_edge(const uint8_t *data, uint8_t len, mp_input_edge_t *e)
{
    if (len != 6 || data[0] >= MP_INPUT_COUNT || data[1] > 1) {
        return false;
    }
    e->input = data[0];
    e->state = data[1];
    e->time = mp_get_u16(&data[2]);
    e->all = data[4];
    e->seq = data[5];
    return true;
}

void mp_input_encode_meas(const mp_input_meas_t *m, uint8_t *data, uint8_t *len)
{
    data[0] = m->kind;
    if (m->kind == MP_IN_TPDO2_ENV) {
        mp_put_u16(&data[1], (uint16_t)m->temp);
        mp_put_u16(&data[3], m->rh);
        *len = 5;
    } else {
        data[1] = m->input;
        mp_put_u16(&data[2], m->mv);
        *len = 4;
    }
}

bool mp_input_decode_meas(const uint8_t *data, uint8_t len, mp_input_meas_t *m)
{
    if (len == 5 && data[0] == MP_IN_TPDO2_ENV) {
        m->kind = MP_IN_TPDO2_ENV;
        m->temp = (int16_t)mp_get_u16(&data[1]);
        m->rh = mp_get_u16(&data[3]);
        return true;
    }
    if (len == 4 && data[0] == MP_IN_TPDO2_ANALOG && data[1] < MP_INPUT_COUNT) {
        m->kind = MP_IN_TPDO2_ANALOG;
        m->input = data[1];
        m->mv = mp_get_u16(&data[2]);
        return true;
    }
    return false;
}
