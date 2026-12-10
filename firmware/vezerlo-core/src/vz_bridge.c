/* Vezérlő – a modulbusz és a Matter-oldal közötti réteg (lásd vz_bridge.h) */
#include "vz_bridge.h"

#include <string.h>

#include "mp_regs.h"

static bool is_relay(uint8_t t) { return t == MP_HW_TYPE_RELAY_24V || t == MP_HW_TYPE_RELAY_12V; }

static vz_mod_t *mod_of(vz_bridge_t *b, const mp_module_t *m)
{
    ptrdiff_t i = m - b->master.modules;
    return (i >= 0 && i < MP_MASTER_MAX_MODULES) ? &b->mod[i] : NULL;
}

vz_mod_t *vz_mod(vz_bridge_t *b, uint8_t node)
{
    mp_module_t *m = mp_master_find(&b->master, node);
    return m ? mod_of(b, m) : NULL;
}

/* ---- sor ---- */

static bool q_push(vz_mod_t *v, vz_qitem_t it)
{
    uint8_t next = (uint8_t)((v->qtail + 1u) % VZ_QUEUE_LEN);
    if (next == v->qhead) return false;
    v->q[v->qtail] = it;
    v->qtail = next;
    return true;
}

static void q_clear(vz_mod_t *v)
{
    v->qhead = v->qtail = 0;
    v->waiting = false;
    v->retries = 0;
}

static void q_write(vz_mod_t *v, uint16_t addr, uint32_t value)
{
    q_push(v, (vz_qitem_t){.kind = VZ_Q_WRITE, .addr = addr, .value = value});
}

static bool q_busy(const vz_mod_t *v) { return v->waiting || v->qhead != v->qtail; }

static bool send_light_now(vz_bridge_t *b, uint8_t node, vz_mod_t *v, uint8_t group)
{
    const vz_group_t *g = &v->cfg.u.led.groups[group];
    uint16_t lv[3];
    uint8_t n = vz_mix(g, &v->light[group], lv);
    if (!n) return false;
    uint16_t ds = v->light_transition_ds[group];
    mp_led_cmd_t c = {.first = g->first, .count = n,
                      .transition = ds <= MP_LED_TRANSITION_MAX ? (uint8_t)ds : MP_LED_TRANSITION_REG};
    memcpy(c.level, lv, sizeof(lv));
    uint8_t d[8], len;
    return mp_led_encode_cmd(&c, d, &len) && mp_master_send_rpdo(&b->master, node, 1, d, len);
}

static bool send_relay(vz_bridge_t *b, uint8_t node, uint8_t mask, uint8_t values, uint16_t pulse_ds)
{
    mp_relay_cmd_t c = {.mask = mask, .values = (uint8_t)(values & mask), .on_time_ds = pulse_ds};
    uint8_t d[8], len;
    return mp_relay_encode_cmd(&c, d, &len) && mp_master_send_rpdo(&b->master, node, 1, d, len);
}

static void q_run(vz_bridge_t *b, mp_module_t *m, vz_mod_t *v)
{
    while (!v->waiting && v->qhead != v->qtail && m->online) {
        vz_qitem_t *it = &v->q[v->qhead];
        if (it->kind == VZ_Q_LIGHT) {
            send_light_now(b, m->node_id, v, it->group);
        } else if (it->kind == VZ_Q_RELAY) {
            send_relay(b, m->node_id, (1u << MP_RELAY_COUNT) - 1u, v->relay_req, 0);
        } else {
            if (!mp_master_write(&b->master, m->node_id, it->addr, it->value, b->now_ms)) return;
            v->waiting = true;
            return;
        }
        v->qhead = (uint8_t)((v->qhead + 1u) % VZ_QUEUE_LEN);
    }
}

/* ---- beállítás leküldése (D128) ---- */

/* A LED-modul alapértékei (modul-fw/core/led_app.h: LED_APP_DEFAULT_LIMIT_MA / _TRIP_MA): ha a beállításban nincs
 * limit / trip, ezeket írjuk vissza – különben egy korábbi limit:1000 a modulon maradna. */
#define VZ_LED_DEFAULT_LIMIT_MA 15000u
#define VZ_LED_DEFAULT_TRIP_MA 18000u

static void enqueue_led(vz_mod_t *v)
{
    const vz_led_cfg_t *c = &v->cfg.u.led;
    q_write(v, MP_REG_LED_CURRENT_LIMIT, c->current_limit_ma ? c->current_limit_ma : VZ_LED_DEFAULT_LIMIT_MA);
    q_write(v, MP_REG_LED_TRIP, c->trip_ma ? c->trip_ma : VZ_LED_DEFAULT_TRIP_MA);
    for (uint16_t ch = 0; ch < 6; ch++) {
        /* a 0 a modulon „önteszttel mérendő”: csak a megadott értéket írjuk, különben minden újraküldés törölné az
         * önteszt eredményét (a megadott érték törlését a vz_set_config intézi) */
        if (c->ch_max_ma[ch]) q_write(v, (uint16_t)(MP_REG_LED_CH_MAX + ch), c->ch_max_ma[ch]);
        q_write(v, (uint16_t)(MP_REG_LED_CH_DEADTIME + ch), c->deadtime[ch]);
    }
    for (uint16_t bl = 0; bl < 3; bl++) q_write(v, (uint16_t)(MP_REG_LED_BLOCK_FUSE + bl), c->block_fuse_ma[bl]);
    q_write(v, MP_REG_LED_CONFIGURED, 1);
    for (uint8_t g = 0; g < c->ngroups; g++) {
        if (v->light_valid[g]) q_push(v, (vz_qitem_t){.kind = VZ_Q_LIGHT, .group = g});
    }
}

static void enqueue_relay(vz_mod_t *v)
{
    const vz_relay_cfg_t *c = &v->cfg.u.relay;
    q_write(v, MP_REG_RELAY_INTERLOCK, c->interlock);
    if (c->deadtime_ms) q_write(v, MP_REG_RELAY_DEADTIME, c->deadtime_ms);
    for (uint16_t k = 0; k < MP_RELAY_COUNT; k++) q_write(v, (uint16_t)(MP_REG_RELAY_MAX_ON + k), c->max_on_ms[k]);
    q_write(v, MP_REG_RELAY_CONFIGURED, 1);
    if (v->relay_valid) q_push(v, (vz_qitem_t){.kind = VZ_Q_RELAY});
}

static void enqueue_input(vz_mod_t *v)
{
    const vz_input_cfg_t *c = &v->cfg.u.input;
    q_write(v, MP_REG_IN_INVERT, vz_input_invert_mask(c));
    for (uint16_t i = 0; i < MP_INPUT_COUNT; i++) {
        uint8_t mode = c->type[i] == VZ_IN_OFF ? MP_IN_MODE_OFF
                       : c->type[i] == VZ_IN_ANALOG ? MP_IN_MODE_ANALOG
                                                    : MP_IN_MODE_DIGITAL;
        q_write(v, (uint16_t)(MP_REG_IN_MODE + i), mode);
        if (c->debounce_ms[i]) q_write(v, (uint16_t)(MP_REG_IN_DEBOUNCE + i), c->debounce_ms[i]);
        if (mode == MP_IN_MODE_ANALOG) q_write(v, (uint16_t)(MP_REG_IN_ANALOG_DELTA + i), c->analog_delta[i]);
    }
    if (c->env_set) q_write(v, MP_REG_ENV_PERIOD, c->env_period_s);
    q_write(v, MP_REG_IN_CONFIGURED, 1);
}

static void enqueue_config(vz_mod_t *v)
{
    q_clear(v);
    v->configured = false;
    uint8_t t = v->cfg.hw_type;
    if (t == MP_HW_TYPE_LED) enqueue_led(v);
    else if (is_relay(t)) enqueue_relay(v);
    else if (t == MP_HW_TYPE_INPUT) enqueue_input(v);
}

static bool is_configured_write(uint16_t addr)
{
    return addr == MP_REG_LED_CONFIGURED || addr == MP_REG_RELAY_CONFIGURED || addr == MP_REG_IN_CONFIGURED;
}

static void start_config(vz_bridge_t *b, mp_module_t *m, vz_mod_t *v)
{
    if (m->bootloader) return;
    if (!v->has_cfg && b->hw.cfg_load) {
        char text[VZ_CFG_TEXT_MAX];
        if (b->hw.cfg_load(b->hw.ctx, m->uid32, text, sizeof(text))) {
            v->has_cfg = vz_cfg_parse(m->hw_type, text, &v->cfg, NULL, 0) == 0;
        }
    }
    if (!v->has_cfg || v->cfg.hw_type != m->hw_type) return; /* nincs (érvényes) beállítás: a modul KI marad */
    enqueue_config(v);
    q_run(b, m, v);
}

/* ---- gesztusok és helyi szabályok ---- */

typedef struct {
    vz_bridge_t *b;
    const mp_module_t *m;
} gctx_t;

static void apply_rule(vz_bridge_t *b, const vz_rule_t *r)
{
    mp_module_t *t = mp_master_find(&b->master, r->out_node);
    vz_mod_t *v = t ? mod_of(b, t) : NULL;
    if (!v || !v->has_cfg) return;
    uint8_t idx = (uint8_t)(r->out_index - 1u);
    bool on;
    if (t->hw_type == MP_HW_TYPE_LED) {
        if (idx >= v->cfg.u.led.ngroups) return;
        vz_light_state_t s = v->light_valid[idx] ? v->light[idx] : (vz_light_state_t){.level = 254};
        on = r->action == VZ_ACT_TOGGLE ? !s.on : r->action == VZ_ACT_ON;
        s.on = on;
        if (!s.level) s.level = 254;
        vz_light_set(b, r->out_node, idx, &s, 5); /* 0,5 s */
    } else if (is_relay(t->hw_type)) {
        if (idx >= MP_RELAY_COUNT) return;
        bool cur = (v->relay_req >> idx) & 1u;
        on = r->action == VZ_ACT_TOGGLE ? !cur : r->action == VZ_ACT_ON;
        vz_relay_set(b, r->out_node, idx, on, 0);
    } else {
        return;
    }
    if (b->hw.on_local) b->hw.on_local(b->hw.ctx, t, idx, on);
}

static void on_gesture(void *ctx, uint8_t input, vz_gesture_t g, uint8_t count)
{
    gctx_t *c = ctx;
    vz_bridge_t *b = c->b;
    if (b->hw.on_gesture) b->hw.on_gesture(b->hw.ctx, c->m, input, g, count);
    if (b->ha_online) return; /* a HA dönt; a helyi szabály csak kiesésnél fut (D132) */
    for (uint8_t i = 0; i < b->nrules; i++) {
        if (vz_rule_matches(&b->rules[i], c->m->node_id, input, g, count)) apply_rule(b, &b->rules[i]);
    }
}

/* ---- mp_master callbackek ---- */

static bool cb_send(void *ctx, const mp_frame_t *f)
{
    vz_bridge_t *b = ctx;
    return b->hw.can_send ? b->hw.can_send(b->hw.ctx, f) : false;
}
static uint8_t cb_lookup(void *ctx, uint32_t uid32)
{
    vz_bridge_t *b = ctx;
    return b->hw.nvs_node_lookup ? b->hw.nvs_node_lookup(b->hw.ctx, uid32) : 0;
}
static void cb_store(void *ctx, uint32_t uid32, uint8_t node)
{
    vz_bridge_t *b = ctx;
    if (b->hw.nvs_node_store) b->hw.nvs_node_store(b->hw.ctx, uid32, node);
}
static bool cb_used(void *ctx, uint8_t node)
{
    vz_bridge_t *b = ctx;
    return b->hw.nvs_node_used ? b->hw.nvs_node_used(b->hw.ctx, node) : false;
}

static void cb_event(void *ctx, const mp_module_t *m, mp_event_t ev)
{
    vz_bridge_t *b = ctx;
    vz_mod_t *v = mod_of(b, m);
    if (b->hw.on_module) b->hw.on_module(b->hw.ctx, m, ev);
    if (!v) return;
    switch (ev) {
    case MP_EV_NEW: memset(v, 0, sizeof(*v)); break;
    case MP_EV_BOOTED:
        memset(&v->in, 0, sizeof(v->in)); /* a modul sorszámai újraindultak */
        start_config(b, (mp_module_t *)m, v);
        break;
    case MP_EV_OFFLINE: q_clear(v); break;
    default: break;
    }
}

static void cb_sdo(void *ctx, const mp_module_t *m, uint8_t op, uint16_t addr, uint32_t value, uint8_t err)
{
    vz_bridge_t *b = ctx;
    vz_mod_t *v = mod_of(b, m);
    (void)op;
    (void)value;
    if (!v || !v->waiting) return;
    v->waiting = false;
    if (err == MP_SDO_E_TIMEOUT && v->retries < VZ_SDO_RETRIES) {
        v->retries++;
    } else {
        if (err) v->errors++;
        v->retries = 0;
        v->qhead = (uint8_t)((v->qhead + 1u) % VZ_QUEUE_LEN);
        if (is_configured_write(addr) && !err) {
            v->configured = true;
            if (b->hw.on_configured) b->hw.on_configured(b->hw.ctx, m, &v->cfg);
        }
    }
    q_run(b, (mp_module_t *)m, v);
}

static void cb_pdo(void *ctx, const mp_module_t *m, uint8_t func, const uint8_t *d, uint8_t len)
{
    vz_bridge_t *b = ctx;
    vz_mod_t *v = mod_of(b, m);
    if (!v) return;
    if (m->hw_type == MP_HW_TYPE_LED) {
        mp_led_status_t st;
        mp_led_meas_t me;
        if (func == MP_FUNC_TPDO1 && mp_led_decode_status(d, len, &st) && b->hw.on_led_status) {
            b->hw.on_led_status(b->hw.ctx, m, &st);
        } else if (func == MP_FUNC_TPDO2 && mp_led_decode_meas(d, len, &me) && b->hw.on_led_meas) {
            b->hw.on_led_meas(b->hw.ctx, m, &me);
        }
    } else if (is_relay(m->hw_type)) {
        mp_relay_status_t st;
        if (func == MP_FUNC_TPDO1 && mp_relay_decode_status(d, len, &st)) {
            if (v->configured && !q_busy(v)) {
                v->relay_req = st.requested; /* pl. a max. BE-idő lekapcsolta: a hiteles állapot is KI */
                v->relay_valid = true;
            }
            if (b->hw.on_relay_status) b->hw.on_relay_status(b->hw.ctx, m, &st);
        }
    } else if (m->hw_type == MP_HW_TYPE_INPUT && v->has_cfg) {
        mp_input_edge_t e;
        mp_input_meas_t me;
        if (func == MP_FUNC_TPDO1 && mp_input_decode_edge(d, len, &e)) {
            gctx_t c = {b, m};
            if (b->hw.on_input_edge) b->hw.on_input_edge(b->hw.ctx, m, &e);
            vz_input_edge(&v->in, v->cfg.u.input.type, &e, b->now_ms, on_gesture, &c);
        } else if (func == MP_FUNC_TPDO2 && mp_input_decode_meas(d, len, &me) && b->hw.on_input_meas) {
            b->hw.on_input_meas(b->hw.ctx, m, &me);
        }
    }
}

static void cb_emcy(void *ctx, const mp_module_t *m, uint16_t code, uint32_t flags)
{
    vz_bridge_t *b = ctx;
    if (b->hw.on_emcy) b->hw.on_emcy(b->hw.ctx, m, code, flags);
}

/* ---- API ---- */

void vz_init(vz_bridge_t *b, uint32_t now_ms)
{
    vz_hw_t hw = b->hw;
    vz_rule_t rules[VZ_MAX_RULES];
    uint8_t nrules = b->nrules <= VZ_MAX_RULES ? b->nrules : 0;
    memcpy(rules, b->rules, sizeof(rules));
    memset(b, 0, sizeof(*b));
    b->hw = hw;
    memcpy(b->rules, rules, sizeof(rules)); /* a szabályokat a hívó előre beállíthatta */
    b->nrules = nrules;
    b->ha_online = true;
    b->now_ms = now_ms;
    mp_master_t *m = &b->master;
    m->ctx = b;
    m->send = cb_send;
    m->nvs_lookup = cb_lookup;
    m->nvs_store = cb_store;
    m->nvs_node_used = cb_used;
    m->on_event = cb_event;
    m->on_sdo = cb_sdo;
    m->on_pdo = cb_pdo;
    m->on_emcy = cb_emcy;
    mp_master_init(m, now_ms);
}

void vz_rx(vz_bridge_t *b, const mp_frame_t *f, uint32_t now_ms)
{
    b->now_ms = now_ms;
    mp_master_rx(&b->master, f, now_ms);
}

void vz_tick(vz_bridge_t *b, uint32_t now_ms)
{
    b->now_ms = now_ms;
    mp_master_tick(&b->master, now_ms);
    for (size_t i = 0; i < b->master.count; i++) {
        mp_module_t *m = &b->master.modules[i];
        vz_mod_t *v = &b->mod[i];
        q_run(b, m, v);
        if (m->hw_type == MP_HW_TYPE_INPUT && v->has_cfg) {
            gctx_t c = {b, m};
            vz_input_tick(&v->in, v->cfg.u.input.type, now_ms, on_gesture, &c);
        }
    }
}

bool vz_light_set(vz_bridge_t *b, uint8_t node, uint8_t group, const vz_light_state_t *s, uint16_t transition_ds)
{
    mp_module_t *m = mp_master_find(&b->master, node);
    vz_mod_t *v = m ? mod_of(b, m) : NULL;
    if (!v || !v->has_cfg || v->cfg.hw_type != MP_HW_TYPE_LED || group >= v->cfg.u.led.ngroups) return false;
    v->light[group] = *s;
    v->light_valid[group] = true; /* a hiteles állapot itt van (D22) */
    v->light_transition_ds[group] = transition_ds;
    if (!m->online || !v->configured) return true; /* a beállítás végén úgyis kimegy */
    if (transition_ds > MP_LED_TRANSITION_MAX) {
        q_write(v, MP_REG_LED_TRANSITION_MS, (uint32_t)transition_ds * 100u);
        q_push(v, (vz_qitem_t){.kind = VZ_Q_LIGHT, .group = group});
        q_run(b, m, v);
        return true;
    }
    if (q_busy(v)) {
        q_push(v, (vz_qitem_t){.kind = VZ_Q_LIGHT, .group = group}); /* a sorrend számít */
        return true;
    }
    return send_light_now(b, node, v, group);
}

bool vz_relay_set(vz_bridge_t *b, uint8_t node, uint8_t k, bool on, uint16_t pulse_ds)
{
    mp_module_t *m = mp_master_find(&b->master, node);
    vz_mod_t *v = m ? mod_of(b, m) : NULL;
    if (!v || !is_relay(m->hw_type) || k >= MP_RELAY_COUNT) return false;
    uint8_t bit = (uint8_t)(1u << k);
    v->relay_req = (uint8_t)(on && !pulse_ds ? (v->relay_req | bit) : (v->relay_req & ~bit));
    v->relay_valid = true; /* az impulzus nem „állapot”: újraindult modulnak nem küldjük újra */
    if (!m->online || !v->configured) return true;
    if (q_busy(v)) {
        q_push(v, (vz_qitem_t){.kind = VZ_Q_RELAY});
        return true;
    }
    return send_relay(b, node, bit, on ? bit : 0u, on ? pulse_ds : 0u);
}

bool vz_set_config(vz_bridge_t *b, uint8_t node, const char *text, char *err, size_t errlen)
{
    mp_module_t *m = mp_master_find(&b->master, node);
    vz_mod_t *v = m ? mod_of(b, m) : NULL;
    if (!v) {
        if (err && errlen) strncpy(err, "nincs ilyen modul", errlen - 1);
        return false;
    }
    vz_cfg_t cfg;
    if (vz_cfg_parse(m->hw_type, text, &cfg, err, errlen)) return false;
    bool was_led = v->has_cfg && v->cfg.hw_type == MP_HW_TYPE_LED && m->hw_type == MP_HW_TYPE_LED;
    bool same_layout = was_led && v->cfg.u.led.ngroups == cfg.u.led.ngroups;
    for (uint8_t g = 0; same_layout && g < cfg.u.led.ngroups; g++) {
        const vz_group_t *o = &v->cfg.u.led.groups[g], *n = &cfg.u.led.groups[g];
        same_layout = o->type == n->type && o->first == n->first;
    }
    uint16_t clear_max = 0; /* bitmaszk: a korábban megadott CH_MAX, ami most nincs → 0 (önteszt) */
    if (was_led)
        for (uint8_t ch = 0; ch < 6; ch++)
            if (v->cfg.u.led.ch_max_ma[ch] && !cfg.u.led.ch_max_ma[ch]) clear_max |= (uint16_t)(1u << ch);
    if (m->online && m->hw_type == MP_HW_TYPE_LED && !same_layout) {
        /* a régi lámpák KI: a csoportok megváltoztak */
        mp_led_cmd_t off = {.first = 0, .count = 3};
        uint8_t d[8], len;
        if (mp_led_encode_cmd(&off, d, &len)) mp_master_send_rpdo(&b->master, node, 1, d, len);
        off.first = 3;
        if (mp_led_encode_cmd(&off, d, &len)) mp_master_send_rpdo(&b->master, node, 1, d, len);
    }
    /* változatlan csoportokkal a lámpák állapota marad (a beállítás végén újra kimegy); különben elölről */
    if (!same_layout) memset(v->light_valid, 0, sizeof(v->light_valid));
    v->cfg = cfg;
    v->has_cfg = true;
    if (b->hw.cfg_store) {
        char canon[VZ_CFG_TEXT_MAX];
        if (vz_cfg_format(&cfg, canon, sizeof(canon)) >= 0) b->hw.cfg_store(b->hw.ctx, m->uid32, canon);
    }
    enqueue_config(v);
    for (uint16_t ch = 0; ch < 6; ch++)
        if (clear_max & (1u << ch)) q_write(v, (uint16_t)(MP_REG_LED_CH_MAX + ch), 0);
    q_run(b, m, v);
    return true;
}

bool vz_set_rules(vz_bridge_t *b, const char *text, char *err, size_t errlen)
{
    vz_rule_t r[VZ_MAX_RULES];
    uint8_t n;
    if (vz_rules_parse(text, r, VZ_MAX_RULES, &n, err, errlen)) return false;
    memcpy(b->rules, r, sizeof(r));
    b->nrules = n;
    return true;
}
