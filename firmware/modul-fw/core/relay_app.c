/* Relémodul – alkalmazás (lásd relay_app.h) */
#include "relay_app.h"

#include <string.h>

#include "mp_regs.h"

static uint8_t reg_read(void *ctx, uint16_t addr, uint32_t *v)
{
    relay_app_t *a = ctx;
    relay_engine_t *e = &a->eng;
    if (addr >= MP_REG_RELAY_MAX_ON && addr < MP_REG_RELAY_MAX_ON + RELAY_N) {
        *v = e->max_on_ms[addr - MP_REG_RELAY_MAX_ON];
    } else if (addr >= MP_REG_RELAY_SWITCHES && addr < MP_REG_RELAY_SWITCHES + RELAY_N) {
        *v = e->switches[addr - MP_REG_RELAY_SWITCHES];
    } else {
        switch (addr) {
        case MP_REG_UPTIME: *v = a->uptime_ms / 1000u; break;
        case MP_REG_VBUS_MV: *v = a->vbus_mv; break;
        case MP_REG_VIN_MV: *v = a->vin_mv; break;
        case MP_REG_TEMP: *v = (uint16_t)a->temp; break;
        case MP_REG_MCU_TEMP: *v = (uint16_t)a->mcu_temp; break;
        case MP_REG_CAN_ERRORS: *v = a->can_errors; break;
        case MP_REG_CAN_BUSOFF: *v = a->can_busoff; break;
        case MP_REG_RELAY_COUNT: *v = RELAY_N; break;
        case MP_REG_RELAY_STATE: *v = e->out; break;
        case MP_REG_RELAY_INTERLOCK: *v = e->interlock; break;
        case MP_REG_RELAY_DEADTIME: *v = e->deadtime_ms; break;
        case MP_REG_RELAY_CONFIGURED: *v = e->configured ? 1u : 0u; break;
        default: return MP_SDO_E_NO_REG;
        }
    }
    return MP_SDO_E_OK;
}

static uint8_t reg_write(void *ctx, uint16_t addr, uint32_t v)
{
    relay_app_t *a = ctx;
    relay_engine_t *e = &a->eng;
    if (addr >= MP_REG_RELAY_MAX_ON && addr < MP_REG_RELAY_MAX_ON + RELAY_N) {
        if (v > 86400000u) return MP_SDO_E_VALUE; /* legfeljebb 1 nap */
        e->max_on_ms[addr - MP_REG_RELAY_MAX_ON] = v;
        return MP_SDO_E_OK;
    }
    switch (addr) {
    case MP_REG_RELAY_INTERLOCK:
        if (v > 3u) return MP_SDO_E_VALUE;
        e->interlock = (uint8_t)v;
        return MP_SDO_E_OK;
    case MP_REG_RELAY_DEADTIME:
        if (v < 50u || v > 10000u) return MP_SDO_E_VALUE;
        e->deadtime_ms = (uint16_t)v;
        return MP_SDO_E_OK;
    case MP_REG_RELAY_CONFIGURED:
        if (v > 1u) return MP_SDO_E_VALUE;
        e->configured = v == 1u;
        return MP_SDO_E_OK;
    default:
        return MP_SDO_E_READ_ONLY;
    }
}

#define RO(addr, size) {addr, size, MP_ACC_R, NULL, reg_read, reg_write}
#define RW(addr, size) {addr, size, MP_ACC_RW, NULL, reg_read, reg_write}

static const mp_reg_t regs[] = {
    RO(MP_REG_UPTIME, 4),        RO(MP_REG_VBUS_MV, 2),          RO(MP_REG_VIN_MV, 2),
    RO(MP_REG_TEMP, 2),          RO(MP_REG_MCU_TEMP, 2),         RO(MP_REG_CAN_ERRORS, 2),
    RO(MP_REG_CAN_BUSOFF, 2),    RO(MP_REG_RELAY_COUNT, 1),      RO(MP_REG_RELAY_STATE, 1),
    RW(MP_REG_RELAY_INTERLOCK, 1), RW(MP_REG_RELAY_DEADTIME, 2), RW(MP_REG_RELAY_CONFIGURED, 1),
    RW(MP_REG_RELAY_MAX_ON + 0, 4), RW(MP_REG_RELAY_MAX_ON + 1, 4), RW(MP_REG_RELAY_MAX_ON + 2, 4),
    RW(MP_REG_RELAY_MAX_ON + 3, 4), RO(MP_REG_RELAY_SWITCHES + 0, 4), RO(MP_REG_RELAY_SWITCHES + 1, 4),
    RO(MP_REG_RELAY_SWITCHES + 2, 4), RO(MP_REG_RELAY_SWITCHES + 3, 4),
};

static bool cb_send(void *ctx, const mp_frame_t *f)
{
    relay_app_t *a = ctx;
    return a->hw.can_send ? a->hw.can_send(a->hw.ctx, f) : false;
}

static void cb_pdo(void *ctx, uint8_t func, const uint8_t *data, uint8_t len)
{
    relay_app_t *a = ctx;
    mp_relay_cmd_t c;
    if (func == MP_FUNC_RPDO1 && mp_relay_decode_cmd(data, len, &c)) relay_cmd(&a->eng, &c);
}

static void cb_nmt(void *ctx, uint8_t cmd, uint8_t arg)
{
    relay_app_t *a = ctx;
    if (cmd == MP_NMT_RESET_NODE && a->hw.reset) a->hw.reset(a->hw.ctx);
    if (cmd == MP_NMT_BOOTLOADER && a->hw.enter_bootloader) a->hw.enter_bootloader(a->hw.ctx);
    if (cmd == MP_NMT_IDENTIFY && a->hw.identify) a->hw.identify(a->hw.ctx, arg);
}

static void cb_node_id(void *ctx, uint8_t node)
{
    relay_app_t *a = ctx;
    if (node) a->status_sent = false;
}

void relay_app_init(relay_app_t *a, const uint8_t uid[12], uint8_t hw_type, uint8_t hw_rev, uint32_t now_ms)
{
    relay_app_hw_t hw = a->hw;
    memset(a, 0, sizeof(*a));
    a->hw = hw;
    relay_init(&a->eng);
    mp_node_t *n = &a->node;
    memcpy(n->uid, uid, sizeof(n->uid));
    n->hw_type = hw_type;
    n->hw_rev = hw_rev;
    n->fw_major = RELAY_APP_FW_MAJOR;
    n->fw_minor = RELAY_APP_FW_MINOR;
    n->regs = regs;
    n->reg_count = sizeof(regs) / sizeof(regs[0]);
    n->ctx = a;
    n->send = cb_send;
    n->on_pdo = cb_pdo;
    n->on_nmt = cb_nmt;
    n->on_node_id = cb_node_id;
    mp_node_init(n, now_ms);
    a->last_tick_ms = now_ms;
    if (a->hw.set_outputs) a->hw.set_outputs(a->hw.ctx, 0); /* bekapcsoláskor minden KI */
    a->out_valid = true;
}

void relay_app_rx(relay_app_t *a, const mp_frame_t *f, uint32_t now_ms) { mp_node_rx(&a->node, f, now_ms); }

void relay_app_set_vin(relay_app_t *a, uint16_t vin_mv)
{
    a->vin_mv = vin_mv;
    uint16_t min = a->node.hw_type == MP_HW_TYPE_RELAY_12V ? RELAY_APP_MIN_COIL_MV_12V : RELAY_APP_MIN_COIL_MV_24V;
    bool ok = vin_mv >= min;
    relay_coil_voltage_ok(&a->eng, ok);
    if (!ok && !(a->node.err_flags & MP_ERR_VIN_LOW)) mp_node_set_errors(&a->node, MP_ERR_VIN_LOW, 0, MP_EMCY_VOLTAGE);
    if (ok && (a->node.err_flags & MP_ERR_VIN_LOW)) mp_node_set_errors(&a->node, 0, MP_ERR_VIN_LOW, MP_EMCY_NONE);
}

void relay_app_tick(relay_app_t *a, uint32_t now_ms)
{
    uint32_t dt = now_ms - a->last_tick_ms;
    a->last_tick_ms = now_ms;
    a->uptime_ms += dt;
    relay_tick(&a->eng, dt);
    uint8_t out = relay_outputs(&a->eng);
    if (out != a->last_out || !a->out_valid) {
        if (a->hw.set_outputs) a->hw.set_outputs(a->hw.ctx, out);
        a->last_out = out;
        a->out_valid = true;
    }
    mp_node_tick(&a->node, now_ms);
    if (!a->node.node_id) return;
    mp_relay_status_t st;
    relay_get_status(&a->eng, &st);
    if (!a->status_sent || memcmp(&st, &a->last_status, sizeof(st)) != 0) {
        uint8_t d[8], len;
        mp_relay_encode_status(&st, d, &len);
        if (mp_node_send_tpdo(&a->node, 1, d, len)) {
            a->last_status = st;
            a->status_sent = true;
        }
    }
}
