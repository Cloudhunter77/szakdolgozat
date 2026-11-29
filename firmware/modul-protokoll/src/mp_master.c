/* Modul-protokoll – a vezérlő oldala (lásd mp_master.h) */
#include "mp_master.h"

#include <string.h>

static bool send(mp_master_t *m, const mp_frame_t *f) { return m->send ? m->send(m->ctx, f) : false; }

static void event(mp_master_t *m, const mp_module_t *mod, mp_event_t ev)
{
    if (m->on_event) {
        m->on_event(m->ctx, mod, ev);
    }
}

mp_module_t *mp_master_find(mp_master_t *m, uint8_t node)
{
    for (size_t i = 0; i < m->count; i++) {
        if (m->modules[i].node_id == node) {
            return &m->modules[i];
        }
    }
    return NULL;
}

mp_module_t *mp_master_find_uid(mp_master_t *m, uint32_t uid32)
{
    for (size_t i = 0; i < m->count; i++) {
        if (m->modules[i].uid32 == uid32) {
            return &m->modules[i];
        }
    }
    return NULL;
}

void mp_master_init(mp_master_t *m, uint32_t now_ms)
{
    memset(m->modules, 0, sizeof(m->modules));
    m->count = 0;
    m->next_hb_ms = now_ms;
    /* minden modul felejtse el a címét és jelentkezzen be újra – így a tábla a vezérlő újraindulása után is
     * teljes; a kimeneteiket közben megtartják (D22) */
    mp_master_nmt(m, MP_NMT_RESET_COMM, 0, 0);
}

static bool node_free(mp_master_t *m, uint8_t node)
{
    if (mp_master_find(m, node)) {
        return false;
    }
    return !(m->nvs_node_used && m->nvs_node_used(m->ctx, node));
}

static void handle_hello(mp_master_t *m, const mp_hello_t *h, uint32_t now_ms)
{
    mp_module_t *mod = mp_master_find_uid(m, h->uid32);
    bool is_new = false;

    if (!mod) {
        if (m->count >= MP_MASTER_MAX_MODULES) {
            return; /* betelt a tábla */
        }
        uint8_t node = m->nvs_lookup ? m->nvs_lookup(m->ctx, h->uid32) : 0;
        if (node < MP_NODE_MIN || node > MP_NODE_MAX || mp_master_find(m, node)) {
            node = 0;
        }
        if (node == 0) {
            for (uint8_t n = MP_NODE_MIN; n <= MP_NODE_MAX; n++) {
                if (node_free(m, n)) {
                    node = n;
                    break;
                }
            }
            if (node == 0) {
                return; /* nincs szabad cím */
            }
            is_new = true;
            if (m->nvs_store) {
                m->nvs_store(m->ctx, h->uid32, node);
            }
        }
        mod = &m->modules[m->count++];
        memset(mod, 0, sizeof(*mod));
        mod->uid32 = h->uid32;
        mod->node_id = node;
    }

    mod->hw_type = h->hw_type;
    mod->hw_rev = h->hw_rev;
    mod->fw_major = h->fw_major;
    mod->fw_minor = h->fw_minor;
    mod->proto = h->proto;
    mod->bootloader = h->bootloader;
    mod->booted_pending = true;
    mod->last_seen_ms = now_ms;

    if (is_new) {
        event(m, mod, MP_EV_NEW);
    }
    mp_frame_t f;
    mp_make_assign(&f, mod->uid32, mod->node_id);
    send(m, &f);
}

static void handle_hb(mp_master_t *m, uint8_t node, const mp_frame_t *f, uint32_t now_ms)
{
    mp_module_t *mod = mp_master_find(m, node);
    if (!mod) {
        /* ismeretlen cím (pl. a vezérlő újraindult, és a RESET_COMM elveszett) → jelentkezzen be újra */
        mp_master_nmt(m, MP_NMT_RESET_COMM, node, 0);
        return;
    }
    uint8_t state = f->len >= 1 ? f->data[0] : MP_STATE_OPERATIONAL;
    uint32_t err = f->len >= 5 ? mp_get_u32(&f->data[1]) : 0;
    bool changed = (state != mod->state) || (err != mod->err_flags);
    mod->state = state;
    mod->err_flags = err;
    mod->last_seen_ms = now_ms;

    if (!mod->online) {
        mod->online = true;
        event(m, mod, MP_EV_ONLINE);
    } else if (changed) {
        event(m, mod, MP_EV_ERRORS);
    }
    if (mod->booted_pending) {
        mod->booted_pending = false;
        event(m, mod, MP_EV_BOOTED);
    }
}

static void handle_sdo_resp(mp_master_t *m, mp_module_t *mod, const mp_frame_t *f)
{
    if (!mod->sdo_pending || f->len < 8) {
        return;
    }
    uint8_t op = f->data[0];
    uint16_t addr = mp_get_u16(&f->data[1]);
    if (addr != mod->sdo_addr && !(op == MP_SDO_ERR && addr == 0)) {
        return; /* nem erre a kérésre jött */
    }
    mod->sdo_pending = false;
    if (m->on_sdo) {
        if (op == MP_SDO_ERR) {
            m->on_sdo(m->ctx, mod, mod->sdo_op, mod->sdo_addr, 0, f->data[3] ? f->data[3] : MP_SDO_E_FAIL);
        } else {
            m->on_sdo(m->ctx, mod, mod->sdo_op, mod->sdo_addr, mp_get_u32(&f->data[4]), MP_SDO_E_OK);
        }
    }
}

void mp_master_rx(mp_master_t *m, const mp_frame_t *f, uint32_t now_ms)
{
    if (f->ext) {
        mp_hello_t h;
        if (mp_parse_hello(f, &h)) {
            handle_hello(m, &h, now_ms);
        }
        return;
    }
    uint8_t func = MP_ID_FUNC(f->id);
    uint8_t node = MP_ID_NODE(f->id);
    if (node == MP_NODE_CONTROLLER) {
        return; /* NMT / saját heartbeat (másik vezérlő nem lehet a buszon) */
    }
    if (func == MP_FUNC_HB) {
        handle_hb(m, node, f, now_ms);
        return;
    }
    mp_module_t *mod = mp_master_find(m, node);
    if (!mod) {
        return;
    }
    switch (func) {
    case MP_FUNC_EMCY:
        if (m->on_emcy && f->len >= 6) {
            m->on_emcy(m->ctx, mod, mp_get_u16(&f->data[0]), mp_get_u32(&f->data[2]));
        }
        break;
    case MP_FUNC_TPDO1:
    case MP_FUNC_TPDO2:
        if (m->on_pdo) {
            m->on_pdo(m->ctx, mod, func, f->data, f->len);
        }
        break;
    case MP_FUNC_SDO_TX:
        handle_sdo_resp(m, mod, f);
        break;
    default:
        break;
    }
}

void mp_master_tick(mp_master_t *m, uint32_t now_ms)
{
    if (mp_due(now_ms, m->next_hb_ms)) {
        mp_frame_t f;
        mp_make_hb(&f, MP_NODE_CONTROLLER, MP_STATE_OPERATIONAL, 0);
        if (send(m, &f)) {
            m->next_hb_ms = now_ms + MP_HB_PERIOD_MS;
        }
    }
    for (size_t i = 0; i < m->count; i++) {
        mp_module_t *mod = &m->modules[i];
        if (mod->sdo_pending && mp_due(now_ms, mod->sdo_deadline_ms)) {
            mod->sdo_pending = false;
            if (m->on_sdo) {
                m->on_sdo(m->ctx, mod, mod->sdo_op, mod->sdo_addr, 0, MP_SDO_E_TIMEOUT);
            }
        }
        if (mod->online && mp_due(now_ms, mod->last_seen_ms + MP_TIMEOUT_MS)) {
            mod->online = false;
            event(m, mod, MP_EV_OFFLINE);
        }
    }
}

static bool sdo_request(mp_master_t *m, uint8_t node, uint8_t op, uint16_t addr, uint32_t value, uint32_t now_ms)
{
    mp_module_t *mod = mp_master_find(m, node);
    if (!mod || !mod->online || mod->sdo_pending) {
        return false;
    }
    mp_frame_t f;
    mp_make_sdo(&f, MP_FUNC_SDO_RX, node, op, addr, 0, value);
    if (!send(m, &f)) {
        return false;
    }
    mod->sdo_pending = true;
    mod->sdo_op = op;
    mod->sdo_addr = addr;
    mod->sdo_deadline_ms = now_ms + MP_SDO_TIMEOUT_MS;
    return true;
}

bool mp_master_read(mp_master_t *m, uint8_t node, uint16_t addr, uint32_t now_ms)
{
    return sdo_request(m, node, MP_SDO_READ, addr, 0, now_ms);
}

bool mp_master_write(mp_master_t *m, uint8_t node, uint16_t addr, uint32_t value, uint32_t now_ms)
{
    return sdo_request(m, node, MP_SDO_WRITE, addr, value, now_ms);
}

bool mp_master_send_rpdo(mp_master_t *m, uint8_t node, uint8_t pdo, const uint8_t *data, uint8_t len)
{
    if ((pdo != 1 && pdo != 2) || !mp_master_find(m, node)) {
        return false;
    }
    mp_frame_t f;
    if (!mp_make_pdo(&f, pdo == 1 ? MP_FUNC_RPDO1 : MP_FUNC_RPDO2, node, data, len)) {
        return false;
    }
    return send(m, &f);
}

bool mp_master_nmt(mp_master_t *m, uint8_t cmd, uint8_t node, uint8_t arg)
{
    mp_frame_t f;
    mp_make_nmt(&f, cmd, node, arg);
    return send(m, &f);
}
