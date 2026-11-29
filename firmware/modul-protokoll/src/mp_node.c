/* Modul-protokoll – a modul oldala (lásd mp_node.h) */
#include "mp_node.h"

#include <string.h>

#include "mp_regs.h"

static uint32_t rng_next(mp_node_t *n)
{
    /* xorshift32 – a UID-ból vetve, így minden modul máshogy késleltet */
    uint32_t x = n->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    n->rng = x;
    return x;
}

static uint32_t jitter(mp_node_t *n) { return rng_next(n) % (MP_HELLO_JITTER_MS + 1u); }

static bool send(mp_node_t *n, const mp_frame_t *f) { return n->send ? n->send(n->ctx, f) : false; }

static bool send_hello(mp_node_t *n)
{
    mp_hello_t h = {
        .uid32 = n->uid32,
        .hw_type = n->hw_type,
        .hw_rev = n->hw_rev,
        .fw_major = n->fw_major,
        .fw_minor = n->fw_minor,
        .proto = MP_PROTO_VERSION,
        .bootloader = n->bootloader,
    };
    mp_frame_t f;
    mp_make_hello(&f, &h);
    return send(n, &f);
}

static bool send_hb(mp_node_t *n)
{
    mp_frame_t f;
    mp_make_hb(&f, n->node_id, n->state, n->err_flags);
    return send(n, &f);
}

static void set_node_id(mp_node_t *n, uint8_t node, uint32_t now_ms)
{
    if (n->node_id == node) {
        return;
    }
    n->node_id = node;
    if (node) {
        n->next_hb_ms = now_ms; /* a címet azonnali heartbeattel nyugtázza */
    } else {
        n->next_hello_ms = now_ms + jitter(n);
    }
    if (n->on_node_id) {
        n->on_node_id(n->ctx, node);
    }
}

void mp_node_init(mp_node_t *n, uint32_t now_ms)
{
    n->uid32 = mp_crc32(n->uid, sizeof(n->uid));
    n->rng = n->uid32 ? n->uid32 : 0x9E3779B9u;
    n->node_id = 0;
    n->state = n->bootloader ? MP_STATE_BOOTLOADER : MP_STATE_OPERATIONAL;
    n->err_flags = 0;
    n->hb_period_ms = MP_HB_PERIOD_MS;
    n->next_hello_ms = now_ms + jitter(n);
    n->next_hb_ms = now_ms;
    n->last_ctrl_hb_ms = now_ms;
    n->ctrl_present = false;
}

/* ---- regiszterek ---- */

static const mp_reg_t *find_reg(const mp_node_t *n, uint16_t addr)
{
    for (size_t i = 0; i < n->reg_count; i++) {
        if (n->regs[i].addr == addr) {
            return &n->regs[i];
        }
    }
    return NULL;
}

/* A könyvtár saját regiszterei. Visszatérés: 0xFF = nem a könyvtáré, különben MP_SDO_E_* */
#define NOT_BUILTIN 0xFFu

static uint8_t builtin_read(const mp_node_t *n, uint16_t addr, uint32_t *v, uint8_t *size)
{
    switch (addr) {
    case MP_REG_PROTO_VERSION: *v = MP_PROTO_VERSION; *size = 1; return 0;
    case MP_REG_HW_TYPE: *v = n->hw_type; *size = 1; return 0;
    case MP_REG_HW_REV: *v = n->hw_rev; *size = 1; return 0;
    case MP_REG_FW_VERSION: *v = ((uint32_t)n->fw_major << 8) | n->fw_minor; *size = 2; return 0;
    case MP_REG_UID0: *v = mp_get_u32(&n->uid[0]); *size = 4; return 0;
    case MP_REG_UID1: *v = mp_get_u32(&n->uid[4]); *size = 4; return 0;
    case MP_REG_UID2: *v = mp_get_u32(&n->uid[8]); *size = 4; return 0;
    case MP_REG_UID32: *v = n->uid32; *size = 4; return 0;
    case MP_REG_NODE_ID: *v = n->node_id; *size = 1; return 0;
    case MP_REG_ERROR_FLAGS: *v = n->err_flags; *size = 4; return 0;
    case MP_REG_HB_PERIOD: *v = n->hb_period_ms; *size = 2; return 0;
    default: return NOT_BUILTIN;
    }
}

static uint8_t builtin_write(mp_node_t *n, uint16_t addr, uint32_t v)
{
    switch (addr) {
    case MP_REG_PROTO_VERSION:
    case MP_REG_HW_TYPE:
    case MP_REG_HW_REV:
    case MP_REG_FW_VERSION:
    case MP_REG_UID0:
    case MP_REG_UID1:
    case MP_REG_UID2:
    case MP_REG_UID32:
    case MP_REG_NODE_ID:
        return MP_SDO_E_READ_ONLY;
    case MP_REG_ERROR_FLAGS:
        mp_node_set_errors(n, 0, v, MP_EMCY_NONE); /* W1C */
        return 0;
    case MP_REG_HB_PERIOD:
        if (v < 100u || v > 10000u) {
            return MP_SDO_E_VALUE;
        }
        n->hb_period_ms = (uint16_t)v;
        return 0;
    default:
        return NOT_BUILTIN;
    }
}

static uint8_t reg_read(mp_node_t *n, uint16_t addr, uint32_t *v, uint8_t *size)
{
    uint8_t e = builtin_read(n, addr, v, size);
    if (e != NOT_BUILTIN) {
        return e;
    }
    const mp_reg_t *r = find_reg(n, addr);
    if (!r) {
        return MP_SDO_E_NO_REG;
    }
    if (!(r->access & MP_ACC_R)) {
        return MP_SDO_E_WRITE_ONLY;
    }
    *size = r->size;
    *v = 0;
    if (r->ptr) {
        memcpy(v, r->ptr, r->size); /* little-endian célgép */
        return 0;
    }
    return r->read ? r->read(n->ctx, addr, v) : MP_SDO_E_FAIL;
}

static uint8_t reg_write(mp_node_t *n, uint16_t addr, uint32_t v, uint8_t *size)
{
    uint8_t e = builtin_write(n, addr, v);
    if (e != NOT_BUILTIN) {
        uint32_t dummy;
        builtin_read(n, addr, &dummy, size);
        return e;
    }
    const mp_reg_t *r = find_reg(n, addr);
    if (!r) {
        return MP_SDO_E_NO_REG;
    }
    if (!(r->access & MP_ACC_W)) {
        return MP_SDO_E_READ_ONLY;
    }
    *size = r->size;
    if (r->size < 4 && (v >> (8u * r->size)) != 0) {
        return MP_SDO_E_VALUE; /* nem fér bele */
    }
    if (r->write) {
        return r->write(n->ctx, addr, v); /* a függvény ellenőrzi az értéket */
    }
    if (r->ptr) {
        memcpy(r->ptr, &v, r->size);
        return 0;
    }
    return MP_SDO_E_FAIL;
}

static void handle_sdo(mp_node_t *n, const mp_frame_t *f)
{
    mp_frame_t resp;
    if (f->len < 4) {
        mp_make_sdo(&resp, MP_FUNC_SDO_TX, n->node_id, MP_SDO_ERR, 0, MP_SDO_E_BAD_REQ, 0);
        send(n, &resp);
        return;
    }
    uint8_t op = f->data[0];
    uint16_t addr = mp_get_u16(&f->data[1]);
    uint32_t v = 0;
    uint8_t size = 0;
    uint8_t e;
    if (op == MP_SDO_READ) {
        e = reg_read(n, addr, &v, &size);
    } else if (op == MP_SDO_WRITE && f->len == 8) {
        v = mp_get_u32(&f->data[4]);
        e = reg_write(n, addr, v, &size);
    } else {
        e = MP_SDO_E_BAD_REQ;
    }
    if (e) {
        mp_make_sdo(&resp, MP_FUNC_SDO_TX, n->node_id, MP_SDO_ERR, addr, e, 0);
    } else {
        mp_make_sdo(&resp, MP_FUNC_SDO_TX, n->node_id, op | 0x40u, addr, size, v);
    }
    send(n, &resp);
}

/* ---- fogadás ---- */

static void handle_nmt(mp_node_t *n, const mp_frame_t *f, uint32_t now_ms)
{
    if (f->len < 2) {
        return;
    }
    uint8_t cmd = f->data[0];
    uint8_t target = f->data[1];
    if (target != 0 && (n->node_id == 0 || target != n->node_id)) {
        return;
    }
    switch (cmd) {
    case MP_NMT_RESET_COMM:
        set_node_id(n, 0, now_ms);
        break;
    case MP_NMT_RESET_NODE:
    case MP_NMT_BOOTLOADER:
    case MP_NMT_IDENTIFY:
        if (n->on_nmt) {
            n->on_nmt(n->ctx, cmd, f->len > 2 ? f->data[2] : 0);
        }
        break;
    default:
        break;
    }
}

void mp_node_rx(mp_node_t *n, const mp_frame_t *f, uint32_t now_ms)
{
    if (f->ext) {
        uint32_t uid32;
        uint8_t node;
        if (mp_parse_assign(f, &uid32, &node) && uid32 == n->uid32 && node >= MP_NODE_MIN &&
            node <= MP_NODE_MAX) {
            set_node_id(n, node, now_ms);
        }
        return; /* más modul HELLO-ja: nem a miénk */
    }

    uint8_t func = MP_ID_FUNC(f->id);
    uint8_t node = MP_ID_NODE(f->id);

    if (f->id == MP_ID(MP_FUNC_NMT, 0)) {
        handle_nmt(n, f, now_ms);
        return;
    }
    if (func == MP_FUNC_HB && node == MP_NODE_CONTROLLER) {
        n->last_ctrl_hb_ms = now_ms;
        if (!n->ctrl_present) {
            n->ctrl_present = true;
            if (n->on_controller) {
                n->on_controller(n->ctx, true);
            }
        }
        return;
    }
    if (n->node_id == 0 || node != n->node_id) {
        return;
    }
    switch (func) {
    case MP_FUNC_SDO_RX:
        handle_sdo(n, f);
        break;
    case MP_FUNC_RPDO1:
    case MP_FUNC_RPDO2:
        if (n->on_pdo) {
            n->on_pdo(n->ctx, func, f->data, f->len);
        }
        break;
    default:
        break;
    }
}

void mp_node_tick(mp_node_t *n, uint32_t now_ms)
{
    if (n->node_id == 0) {
        if (mp_due(now_ms, n->next_hello_ms)) {
            /* ha nem ment ki (tele a TX-sor), a következő tickben újra */
            if (send_hello(n)) {
                n->next_hello_ms = now_ms + MP_HELLO_PERIOD_MS + jitter(n);
            }
        }
    } else if (mp_due(now_ms, n->next_hb_ms)) {
        if (send_hb(n)) {
            n->next_hb_ms = now_ms + n->hb_period_ms;
        }
    }

    if (n->ctrl_present && mp_due(now_ms, n->last_ctrl_hb_ms + MP_TIMEOUT_MS)) {
        n->ctrl_present = false; /* a címet és a kimeneteket megtartjuk (D22) */
        if (n->on_controller) {
            n->on_controller(n->ctx, false);
        }
    }
}

bool mp_node_send_tpdo(mp_node_t *n, uint8_t pdo, const uint8_t *data, uint8_t len)
{
    if (n->node_id == 0 || (pdo != 1 && pdo != 2)) {
        return false;
    }
    mp_frame_t f;
    if (!mp_make_pdo(&f, pdo == 1 ? MP_FUNC_TPDO1 : MP_FUNC_TPDO2, n->node_id, data, len)) {
        return false;
    }
    return send(n, &f);
}

void mp_node_set_errors(mp_node_t *n, uint32_t set_mask, uint32_t clear_mask, uint16_t emcy_code)
{
    uint32_t old = n->err_flags;
    n->err_flags = (old | set_mask) & ~clear_mask;
    if (n->err_flags == old) {
        return;
    }
    if (n->node_id) {
        mp_frame_t f;
        uint32_t new_bits = n->err_flags & ~old;
        if (new_bits || n->err_flags == 0) {
            mp_make_emcy(&f, n->node_id, n->err_flags ? emcy_code : MP_EMCY_NONE, n->err_flags);
            send(n, &f);
        }
        send_hb(n);
    }
}

void mp_node_set_state(mp_node_t *n, uint8_t state)
{
    if (n->state == state) {
        return;
    }
    n->state = state;
    if (n->node_id) {
        send_hb(n);
    }
}
