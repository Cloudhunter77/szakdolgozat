/* LED-modul – alkalmazás (lásd led_app.h) */
#include "led_app.h"

#include <string.h>

#include "mp_regs.h"

#define PWM_HZ 25000u

/* ---- regiszterek ---- */

static uint8_t reg_read(void *ctx, uint16_t addr, uint32_t *v)
{
    led_app_t *a = ctx;
    led_engine_t *e = &a->eng;
    if (addr >= MP_REG_LED_CH_MAX && addr < MP_REG_LED_CH_MAX + LED_CH) {
        *v = e->cfg.ch_max_ma[addr - MP_REG_LED_CH_MAX];
    } else if (addr >= MP_REG_LED_BLOCK_FUSE && addr < MP_REG_LED_BLOCK_FUSE + MP_LED_BLOCKS) {
        *v = e->cfg.block_fuse_ma[addr - MP_REG_LED_BLOCK_FUSE];
    } else if (addr >= MP_REG_LED_CH_LEVEL && addr < MP_REG_LED_CH_LEVEL + LED_CH) {
        *v = led_level(e, (uint8_t)(addr - MP_REG_LED_CH_LEVEL));
    } else if (addr >= MP_REG_LED_CH_STATUS && addr < MP_REG_LED_CH_STATUS + LED_CH) {
        *v = e->status[addr - MP_REG_LED_CH_STATUS];
    } else if (addr >= MP_REG_LED_CH_DEADTIME && addr < MP_REG_LED_CH_DEADTIME + LED_CH) {
        *v = e->cfg.deadtime[addr - MP_REG_LED_CH_DEADTIME];
    } else {
        switch (addr) {
        case MP_REG_UPTIME: *v = a->uptime_ms / 1000u; break;
        case MP_REG_VBUS_MV: *v = a->vbus_mv; break;
        case MP_REG_VIN_MV: *v = a->meas.vin_mv; break;
        case MP_REG_TEMP: *v = (uint16_t)a->meas.temp; break;
        case MP_REG_MCU_TEMP: *v = (uint16_t)a->mcu_temp; break;
        case MP_REG_CAN_ERRORS: *v = a->can_errors; break;
        case MP_REG_CAN_BUSOFF: *v = a->can_busoff; break;
        case MP_REG_LED_CHANNELS: *v = LED_CH; break;
        case MP_REG_LED_PWM_HZ: *v = PWM_HZ; break;
        case MP_REG_LED_CONFIGURED: *v = e->cfg.configured ? 1u : 0u; break;
        case MP_REG_LED_CURRENT_LIMIT: *v = e->cfg.current_limit_ma; break;
        case MP_REG_LED_TRIP: *v = a->trip_ma; break;
        case MP_REG_LED_TRANSITION_MS: *v = e->cfg.long_transition_ms; break;
        default: return MP_SDO_E_NO_REG;
        }
    }
    return MP_SDO_E_OK;
}

static uint8_t reg_write(void *ctx, uint16_t addr, uint32_t v)
{
    led_app_t *a = ctx;
    led_engine_t *e = &a->eng;
    if (addr >= MP_REG_LED_CH_MAX && addr < MP_REG_LED_CH_MAX + LED_CH) {
        if (v > LED_APP_MAX_CH_MA) return MP_SDO_E_VALUE;
        e->cfg.ch_max_ma[addr - MP_REG_LED_CH_MAX] = (uint16_t)v;
    } else if (addr >= MP_REG_LED_BLOCK_FUSE && addr < MP_REG_LED_BLOCK_FUSE + MP_LED_BLOCKS) {
        if (v > 20000u) return MP_SDO_E_VALUE;
        e->cfg.block_fuse_ma[addr - MP_REG_LED_BLOCK_FUSE] = (uint16_t)v;
    } else if (addr >= MP_REG_LED_CH_DEADTIME && addr < MP_REG_LED_CH_DEADTIME + LED_CH) {
        if (v >= e->pwm_full / 4u) return MP_SDO_E_VALUE;
        e->cfg.deadtime[addr - MP_REG_LED_CH_DEADTIME] = (uint16_t)v;
    } else {
        switch (addr) {
        case MP_REG_LED_CONFIGURED:
            if (v > 1) return MP_SDO_E_VALUE;
            e->cfg.configured = v == 1;
            break;
        case MP_REG_LED_CURRENT_LIMIT:
            if (v < 100u || v > LED_APP_DEFAULT_LIMIT_MA) return MP_SDO_E_VALUE;
            e->cfg.current_limit_ma = (uint16_t)v;
            break;
        case MP_REG_LED_TRIP:
            if (v < 1000u || v > LED_APP_MAX_TRIP_MA) return MP_SDO_E_VALUE;
            a->trip_ma = (uint16_t)v;
            if (a->hw.set_trip_ma) a->hw.set_trip_ma(a->hw.ctx, a->trip_ma);
            break;
        case MP_REG_LED_TRANSITION_MS:
            if (v > 3600000u) return MP_SDO_E_VALUE; /* legfeljebb 1 óra */
            e->cfg.long_transition_ms = v;
            break;
        default:
            return MP_SDO_E_READ_ONLY; /* a táblában csak olvashatóként szerepel */
        }
    }
    return MP_SDO_E_OK;
}

#define RO(addr, size) {addr, size, MP_ACC_R, NULL, reg_read, reg_write}
#define RW(addr, size) {addr, size, MP_ACC_RW, NULL, reg_read, reg_write}
#define X6(m, base, size) m((base) + 0, size), m((base) + 1, size), m((base) + 2, size), \
                          m((base) + 3, size), m((base) + 4, size), m((base) + 5, size)

static const mp_reg_t regs[] = {
    RO(MP_REG_UPTIME, 4),
    RO(MP_REG_VBUS_MV, 2),
    RO(MP_REG_VIN_MV, 2),
    RO(MP_REG_TEMP, 2),
    RO(MP_REG_MCU_TEMP, 2),
    RO(MP_REG_CAN_ERRORS, 2),
    RO(MP_REG_CAN_BUSOFF, 2),
    RO(MP_REG_LED_CHANNELS, 1),
    RO(MP_REG_LED_PWM_HZ, 2),
    RW(MP_REG_LED_CONFIGURED, 1),
    RW(MP_REG_LED_CURRENT_LIMIT, 2),
    RW(MP_REG_LED_TRIP, 2),
    RW(MP_REG_LED_TRANSITION_MS, 4),
    X6(RW, MP_REG_LED_CH_MAX, 2),
    RW(MP_REG_LED_BLOCK_FUSE + 0, 2),
    RW(MP_REG_LED_BLOCK_FUSE + 1, 2),
    RW(MP_REG_LED_BLOCK_FUSE + 2, 2),
    X6(RO, MP_REG_LED_CH_LEVEL, 2),
    X6(RO, MP_REG_LED_CH_STATUS, 1),
    X6(RW, MP_REG_LED_CH_DEADTIME, 2),
};

/* ---- protokoll-callbackek ---- */

static bool cb_send(void *ctx, const mp_frame_t *f)
{
    led_app_t *a = ctx;
    return a->hw.can_send ? a->hw.can_send(a->hw.ctx, f) : false;
}

static void cb_pdo(void *ctx, uint8_t func, const uint8_t *data, uint8_t len)
{
    led_app_t *a = ctx;
    if (func != MP_FUNC_RPDO1) {
        return; /* az RPDO2 a LED-modulon még nincs használva */
    }
    mp_led_cmd_t c;
    if (!mp_led_decode_cmd(data, len, &c)) {
        return;
    }
    bool was_tripped = a->eng.tripped;
    led_set(&a->eng, &c);
    if (was_tripped) {
        /* D129: az új parancs engedélyezi újra a kimeneteket */
        if (a->hw.rearm) a->hw.rearm(a->hw.ctx);
        mp_node_set_state(&a->node, MP_STATE_OPERATIONAL);
    }
}

static void cb_nmt(void *ctx, uint8_t cmd, uint8_t arg)
{
    led_app_t *a = ctx;
    switch (cmd) {
    case MP_NMT_RESET_NODE:
        if (a->hw.reset) a->hw.reset(a->hw.ctx);
        break;
    case MP_NMT_BOOTLOADER:
        if (a->hw.enter_bootloader) a->hw.enter_bootloader(a->hw.ctx);
        break;
    case MP_NMT_IDENTIFY:
        if (a->hw.identify) a->hw.identify(a->hw.ctx, arg);
        break;
    default:
        break;
    }
}

static void cb_node_id(void *ctx, uint8_t node)
{
    led_app_t *a = ctx;
    if (node) {
        a->status_sent = false; /* új címmel: állapot és mérés azonnal */
        a->next_meas_ms = a->last_tick_ms;
    }
}

void led_app_init(led_app_t *a, const uint8_t uid[12], uint8_t hw_rev, uint16_t pwm_full, uint32_t now_ms)
{
    led_app_hw_t hw = a->hw; /* a hívó előre kitöltötte */
    memset(a, 0, sizeof(*a));
    a->hw = hw;

    led_init(&a->eng, pwm_full);
    a->eng.cfg.current_limit_ma = LED_APP_DEFAULT_LIMIT_MA;
    a->eng.cfg.long_transition_ms = 1000;
    a->trip_ma = LED_APP_DEFAULT_TRIP_MA;
    if (a->hw.set_trip_ma) a->hw.set_trip_ma(a->hw.ctx, a->trip_ma);

    mp_node_t *n = &a->node;
    memcpy(n->uid, uid, sizeof(n->uid));
    n->hw_type = MP_HW_TYPE_LED;
    n->hw_rev = hw_rev;
    n->fw_major = LED_APP_FW_MAJOR;
    n->fw_minor = LED_APP_FW_MINOR;
    n->regs = regs;
    n->reg_count = sizeof(regs) / sizeof(regs[0]);
    n->ctx = a;
    n->send = cb_send;
    n->on_pdo = cb_pdo;
    n->on_nmt = cb_nmt;
    n->on_node_id = cb_node_id;
    mp_node_init(n, now_ms);

    a->last_tick_ms = now_ms;
    a->next_meas_ms = now_ms;
}

void led_app_rx(led_app_t *a, const mp_frame_t *f, uint32_t now_ms) { mp_node_rx(&a->node, f, now_ms); }

void led_app_set_meas(led_app_t *a, const mp_led_meas_t *m)
{
    a->meas = *m;
    led_measured_current(&a->eng, m->current_ma);
}

void led_app_set_drains(led_app_t *a, const uint16_t drain_mv[LED_CH])
{
    led_drain_diag(&a->eng, a->meas.rail_mv, drain_mv);
}

static void update_errors(led_app_t *a)
{
    bool fuse = false, fet = false;
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        fuse |= (a->eng.status[ch] & MP_LED_ST_FUSE) != 0;
        fet |= (a->eng.status[ch] & MP_LED_ST_FET_SHORT) != 0;
    }
    uint32_t err = a->node.err_flags;
    if (fuse && !(err & MP_ERR_FUSE)) mp_node_set_errors(&a->node, MP_ERR_FUSE, 0, MP_EMCY_FUSE);
    if (!fuse && (err & MP_ERR_FUSE)) mp_node_set_errors(&a->node, 0, MP_ERR_FUSE, MP_EMCY_NONE);
    if (fet && !(err & MP_LED_ERR_FET_SHORT)) mp_node_set_errors(&a->node, MP_LED_ERR_FET_SHORT, 0, MP_EMCY_FUSE);
    if (!fet && (err & MP_LED_ERR_FET_SHORT)) mp_node_set_errors(&a->node, 0, MP_LED_ERR_FET_SHORT, MP_EMCY_NONE);
}

void led_app_tick(led_app_t *a, uint32_t now_ms)
{
    uint32_t dt = now_ms - a->last_tick_ms;
    a->last_tick_ms = now_ms;
    a->uptime_ms += dt;

    if (a->break_flag) {
        a->break_flag = false;
        led_trip(&a->eng);
        mp_node_set_state(&a->node, MP_STATE_ERROR);
        mp_node_set_errors(&a->node, MP_ERR_OVERCURRENT, 0, MP_EMCY_OVERCURRENT);
    }

    led_tick(&a->eng, dt);
    mp_node_tick(&a->node, now_ms);
    update_errors(a);

    if (a->node.node_id == 0) {
        return;
    }

    /* TPDO1: változáskor */
    mp_led_status_t st;
    led_get_status(&a->eng, &st);
    if (!a->status_sent || memcmp(&st, &a->last_status, sizeof(st)) != 0) {
        uint8_t d[8], len;
        mp_led_encode_status(&st, d, &len);
        if (mp_node_send_tpdo(&a->node, 1, d, len)) {
            a->last_status = st;
            a->status_sent = true;
        }
    }

    /* TPDO2: 5 s-onként, ha világít valami, különben 60 s-onként; bekapcsoláskor azonnal */
    bool on = led_any_on(&a->eng);
    if (on && !a->was_on) {
        a->next_meas_ms = now_ms;
    }
    a->was_on = on;
    if (mp_due(now_ms, a->next_meas_ms)) {
        uint8_t d[8], len;
        mp_led_encode_meas(&a->meas, d, &len);
        if (mp_node_send_tpdo(&a->node, 2, d, len)) {
            a->next_meas_ms = now_ms + (on ? MP_LED_MEAS_PERIOD_ON_MS : MP_LED_MEAS_PERIOD_OFF_MS);
        }
    }
}
