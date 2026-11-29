/* Bemeneti modul – alkalmazás (lásd input_app.h) */
#include "input_app.h"

#include <string.h>

#include "mp_regs.h"

static uint8_t reg_read(void *ctx, uint16_t addr, uint32_t *v)
{
    input_app_t *a = ctx;
    input_engine_t *e = &a->eng;
    if (addr >= MP_REG_IN_MODE && addr < MP_REG_IN_MODE + IN_N) {
        *v = e->mode[addr - MP_REG_IN_MODE];
    } else if (addr >= MP_REG_IN_DEBOUNCE && addr < MP_REG_IN_DEBOUNCE + IN_N) {
        *v = e->debounce_ms[addr - MP_REG_IN_DEBOUNCE];
    } else if (addr >= MP_REG_IN_ANALOG && addr < MP_REG_IN_ANALOG + IN_N) {
        *v = e->analog_mv[addr - MP_REG_IN_ANALOG];
    } else if (addr >= MP_REG_IN_ANALOG_DELTA && addr < MP_REG_IN_ANALOG_DELTA + IN_N) {
        *v = e->analog_delta[addr - MP_REG_IN_ANALOG_DELTA];
    } else if (addr >= MP_REG_IN_EDGES && addr < MP_REG_IN_EDGES + IN_N) {
        *v = e->edges[addr - MP_REG_IN_EDGES];
    } else {
        switch (addr) {
        case MP_REG_UPTIME: *v = a->uptime_ms / 1000u; break;
        case MP_REG_VBUS_MV: *v = a->vbus_mv; break;
        case MP_REG_MCU_TEMP: *v = (uint16_t)a->mcu_temp; break;
        case MP_REG_TEMP: *v = (uint16_t)(a->env_temp / 10); break; /* a közös regiszter 0,1 °C-ban */
        case MP_REG_CAN_ERRORS: *v = a->can_errors; break;
        case MP_REG_CAN_BUSOFF: *v = a->can_busoff; break;
        case MP_REG_IN_COUNT: *v = IN_N; break;
        case MP_REG_IN_STATE: *v = e->stable; break;
        case MP_REG_IN_CONFIGURED: *v = a->configured ? 1u : 0u; break;
        case MP_REG_IN_INVERT: *v = e->invert; break;
        case MP_REG_ENV_PERIOD: *v = a->env_period_s; break;
        case MP_REG_ENV_TEMP: *v = (uint16_t)a->env_temp; break;
        case MP_REG_ENV_RH: *v = a->env_rh; break;
        default: return MP_SDO_E_NO_REG;
        }
    }
    return MP_SDO_E_OK;
}

static uint8_t reg_write(void *ctx, uint16_t addr, uint32_t v)
{
    input_app_t *a = ctx;
    input_engine_t *e = &a->eng;
    if (addr >= MP_REG_IN_MODE && addr < MP_REG_IN_MODE + IN_N) {
        if (v > MP_IN_MODE_ANALOG) return MP_SDO_E_VALUE;
        e->mode[addr - MP_REG_IN_MODE] = (uint8_t)v;
        return MP_SDO_E_OK;
    }
    if (addr >= MP_REG_IN_DEBOUNCE && addr < MP_REG_IN_DEBOUNCE + IN_N) {
        if (v < 1u || v > 5000u) return MP_SDO_E_VALUE;
        e->debounce_ms[addr - MP_REG_IN_DEBOUNCE] = (uint16_t)v;
        return MP_SDO_E_OK;
    }
    if (addr >= MP_REG_IN_ANALOG_DELTA && addr < MP_REG_IN_ANALOG_DELTA + IN_N) {
        e->analog_delta[addr - MP_REG_IN_ANALOG_DELTA] = (uint16_t)v;
        return MP_SDO_E_OK;
    }
    switch (addr) {
    case MP_REG_IN_CONFIGURED:
        if (v > 1u) return MP_SDO_E_VALUE;
        a->configured = v == 1u;
        return MP_SDO_E_OK;
    case MP_REG_IN_INVERT:
        if (v >> IN_N) return MP_SDO_E_VALUE;
        input_set_invert(e, (uint8_t)v);
        return MP_SDO_E_OK;
    case MP_REG_ENV_PERIOD:
        if (v > 3600u) return MP_SDO_E_VALUE;
        a->env_period_s = (uint16_t)v;
        a->next_env_ms = a->last_tick_ms;
        return MP_SDO_E_OK;
    default:
        return MP_SDO_E_READ_ONLY;
    }
}

#define RO(addr, size) {addr, size, MP_ACC_R, NULL, reg_read, reg_write}
#define RW(addr, size) {addr, size, MP_ACC_RW, NULL, reg_read, reg_write}
#define X7(m, base, size) m((base) + 0, size), m((base) + 1, size), m((base) + 2, size), m((base) + 3, size), \
                          m((base) + 4, size), m((base) + 5, size), m((base) + 6, size)

static const mp_reg_t regs[] = {
    RO(MP_REG_UPTIME, 4),     RO(MP_REG_VBUS_MV, 2),    RO(MP_REG_TEMP, 2),
    RO(MP_REG_MCU_TEMP, 2),   RO(MP_REG_CAN_ERRORS, 2), RO(MP_REG_CAN_BUSOFF, 2),
    RO(MP_REG_IN_COUNT, 1),   RO(MP_REG_IN_STATE, 1),   RW(MP_REG_IN_CONFIGURED, 1),
    RW(MP_REG_IN_INVERT, 1),  RW(MP_REG_ENV_PERIOD, 2), RO(MP_REG_ENV_TEMP, 2),
    RO(MP_REG_ENV_RH, 2),     X7(RW, MP_REG_IN_MODE, 1), X7(RW, MP_REG_IN_DEBOUNCE, 2),
    X7(RO, MP_REG_IN_ANALOG, 2), X7(RW, MP_REG_IN_ANALOG_DELTA, 2), X7(RO, MP_REG_IN_EDGES, 4),
};

static bool cb_send(void *ctx, const mp_frame_t *f)
{
    input_app_t *a = ctx;
    return a->hw.can_send ? a->hw.can_send(a->hw.ctx, f) : false;
}

static void cb_nmt(void *ctx, uint8_t cmd, uint8_t arg)
{
    input_app_t *a = ctx;
    if (cmd == MP_NMT_RESET_NODE && a->hw.reset) a->hw.reset(a->hw.ctx);
    if (cmd == MP_NMT_BOOTLOADER && a->hw.enter_bootloader) a->hw.enter_bootloader(a->hw.ctx);
    if (cmd == MP_NMT_IDENTIFY && a->hw.identify) a->hw.identify(a->hw.ctx, arg);
}

void input_app_init(input_app_t *a, const uint8_t uid[12], uint8_t hw_rev, uint32_t now_ms)
{
    input_app_hw_t hw = a->hw;
    memset(a, 0, sizeof(*a));
    a->hw = hw;
    input_init(&a->eng);
    a->env_period_s = INPUT_APP_DEFAULT_ENV_PERIOD_S;
    mp_node_t *n = &a->node;
    memcpy(n->uid, uid, sizeof(n->uid));
    n->hw_type = MP_HW_TYPE_INPUT;
    n->hw_rev = hw_rev;
    n->fw_major = INPUT_APP_FW_MAJOR;
    n->fw_minor = INPUT_APP_FW_MINOR;
    n->regs = regs;
    n->reg_count = sizeof(regs) / sizeof(regs[0]);
    n->ctx = a;
    n->send = cb_send;
    n->on_nmt = cb_nmt;
    mp_node_init(n, now_ms);
    a->last_tick_ms = now_ms;
    a->next_env_ms = now_ms;
}

void input_app_rx(input_app_t *a, const mp_frame_t *f, uint32_t now_ms) { mp_node_rx(&a->node, f, now_ms); }

void input_app_set_analog(input_app_t *a, uint8_t input, uint16_t mv) { input_analog(&a->eng, input, mv); }

void input_app_set_env(input_app_t *a, int16_t temp_cdeg, uint16_t rh_cpct)
{
    a->env_temp = temp_cdeg;
    a->env_rh = rh_cpct;
    a->env_valid = true;
}

static bool send_event(input_app_t *a, const input_event_t *ev)
{
    uint8_t d[8], len;
    if (ev->is_analog) {
        mp_input_meas_t m = {.kind = MP_IN_TPDO2_ANALOG, .input = ev->input, .mv = ev->mv};
        mp_input_encode_meas(&m, d, &len);
        return mp_node_send_tpdo(&a->node, 2, d, len);
    }
    mp_input_edge_t e = {.input = ev->input, .state = ev->state, .time = (uint16_t)ev->time_ms,
                         .all = a->eng.stable, .seq = a->seq};
    mp_input_encode_edge(&e, d, &len);
    if (!mp_node_send_tpdo(&a->node, 1, d, len)) return false;
    a->seq++;
    return true;
}

void input_app_tick(input_app_t *a, uint32_t now_ms, uint8_t raw_inputs)
{
    uint32_t dt = now_ms - a->last_tick_ms;
    a->last_tick_ms = now_ms;
    a->uptime_ms += dt;
    input_sample(&a->eng, raw_inputs, dt);
    mp_node_tick(&a->node, now_ms);

    bool can = a->node.node_id && a->configured;
    if (!can) {
        input_event_t ev;
        while (input_pop(&a->eng, &ev)) {
        } /* beállítás nélkül az élek eldobva (a vezérlő nem tudná, mit jelentenek) */
        a->has_pending = false;
        return;
    }
    if (a->has_pending) {
        if (!send_event(a, &a->pending)) return;
        a->has_pending = false;
    }
    input_event_t ev;
    while (input_pop(&a->eng, &ev)) {
        if (!send_event(a, &ev)) {
            a->pending = ev;
            a->has_pending = true;
            return;
        }
    }
    if (a->env_valid && a->env_period_s && mp_due(now_ms, a->next_env_ms)) {
        uint8_t d[8], len;
        mp_input_meas_t m = {.kind = MP_IN_TPDO2_ENV, .temp = a->env_temp, .rh = a->env_rh};
        mp_input_encode_meas(&m, d, &len);
        if (mp_node_send_tpdo(&a->node, 2, d, len)) a->next_env_ms = now_ms + 1000u * a->env_period_s;
    }
}
