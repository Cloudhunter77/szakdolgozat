/*
 * Modul-protokoll – tesztek Linuxon, hardver nélkül.
 * Szimulált busz: egy vezérlő (mp_master) és több modul (mp_node), 1 ms-os lépésekkel.
 * Futtatás: make test
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mp_led.h"
#include "mp_master.h"
#include "mp_node.h"
#include "mp_regs.h"

static int g_checks, g_fails;
#define CHECK(cond)                                                                                         \
    do {                                                                                                    \
        g_checks++;                                                                                         \
        if (!(cond)) {                                                                                      \
            g_fails++;                                                                                      \
            printf("  HIBA %s:%d: %s\n", __FILE__, __LINE__, #cond);                                        \
        }                                                                                                   \
    } while (0)

/* ---------------- szimulált busz ---------------- */

#define MAX_NODES 8
#define QUEUE_LEN 256

typedef struct {
    mp_frame_t f;
    int from; /* -1 = vezérlő, 0.. = modul */
} queued_t;

static struct {
    queued_t q[QUEUE_LEN];
    int head, tail;
    uint32_t now;
    bool drop_all; /* minden keret elvész (pl. a vezérlő RESET_COMM-ja) */
    int frames;
} bus;

typedef struct {
    mp_node_t n;
    bool plugged;
    int idx;
    /* amit az alkalmazás látott */
    uint8_t last_pdo[8], last_pdo_len, last_pdo_func;
    uint8_t last_nmt_cmd, last_nmt_arg;
    int ctrl_lost, ctrl_found;
    uint16_t brightness; /* egy alkalmazás-regiszter (ptr-rel) */
    uint32_t limit;      /* egy alkalmazás-regiszter (függvénnyel) */
} sim_node_t;

static sim_node_t nodes[MAX_NODES];
static int node_count;
static mp_master_t master;
static bool master_on;

/* egyszerű „NVS” a vezérlőnek */
static struct {
    uint32_t uid32[32];
    uint8_t node[32];
    int count;
} nvs;

/* amit a vezérlő alkalmazása látott */
static struct {
    int ev[5];
    uint8_t last_ev_node;
    uint8_t pdo[8], pdo_len, pdo_node;
    uint16_t emcy_code;
    uint32_t emcy_flags;
    int sdo_count;
    uint8_t sdo_err;
    uint32_t sdo_value;
} app;

static bool bus_send(int from, const mp_frame_t *f)
{
    if (bus.drop_all) {
        return true;
    }
    int next = (bus.tail + 1) % QUEUE_LEN;
    if (next == bus.head) {
        return false;
    }
    bus.q[bus.tail].f = *f;
    bus.q[bus.tail].from = from;
    bus.tail = next;
    bus.frames++;
    return true;
}

static bool node_send(void *ctx, const mp_frame_t *f)
{
    sim_node_t *s = ctx;
    return s->plugged ? bus_send(s->idx, f) : true;
}
static bool master_send(void *ctx, const mp_frame_t *f) { (void)ctx; return bus_send(-1, f); }

static void deliver(void)
{
    while (bus.head != bus.tail) {
        queued_t qe = bus.q[bus.head];
        bus.head = (bus.head + 1) % QUEUE_LEN;
        if (qe.from != -1 && master_on) {
            mp_master_rx(&master, &qe.f, bus.now);
        }
        for (int i = 0; i < node_count; i++) {
            if (i != qe.from && nodes[i].plugged) {
                mp_node_rx(&nodes[i].n, &qe.f, bus.now);
            }
        }
    }
}

static void run_ms(uint32_t ms)
{
    while (ms--) {
        bus.now++;
        if (master_on) {
            mp_master_tick(&master, bus.now);
        }
        for (int i = 0; i < node_count; i++) {
            if (nodes[i].plugged) {
                mp_node_tick(&nodes[i].n, bus.now);
            }
        }
        deliver();
    }
}

/* ---------------- modul-alkalmazás ---------------- */

static void n_on_pdo(void *ctx, uint8_t func, const uint8_t *d, uint8_t len)
{
    sim_node_t *s = ctx;
    memcpy(s->last_pdo, d, len);
    s->last_pdo_len = len;
    s->last_pdo_func = func;
}
static void n_on_nmt(void *ctx, uint8_t cmd, uint8_t arg)
{
    sim_node_t *s = ctx;
    s->last_nmt_cmd = cmd;
    s->last_nmt_arg = arg;
}
static void n_on_ctrl(void *ctx, bool present)
{
    sim_node_t *s = ctx;
    if (present) s->ctrl_found++; else s->ctrl_lost++;
}
static uint8_t n_limit_write(void *ctx, uint16_t addr, uint32_t v)
{
    sim_node_t *s = ctx;
    (void)addr;
    if (v > 15000) return MP_SDO_E_VALUE;
    s->limit = v;
    return 0;
}
static uint8_t n_limit_read(void *ctx, uint16_t addr, uint32_t *v)
{
    sim_node_t *s = ctx;
    (void)addr;
    *v = s->limit;
    return 0;
}

#define REG_BRIGHTNESS 0x1000
#define REG_LIMIT 0x1001
#define REG_RO 0x1002
static const uint32_t ro_value = 0xCAFEBABE;

static mp_reg_t regs_tmpl[] = {
    {REG_BRIGHTNESS, 2, MP_ACC_RW, NULL, NULL, NULL},
    {REG_LIMIT, 4, MP_ACC_RW, NULL, n_limit_read, n_limit_write},
    {REG_RO, 4, MP_ACC_R, (void *)&ro_value, NULL, NULL},
};
static mp_reg_t regs[MAX_NODES][3];

static void node_setup(int i, uint8_t uid_seed)
{
    sim_node_t *s = &nodes[i];
    memset(s, 0, sizeof(*s));
    s->idx = i;
    s->plugged = true;
    for (int k = 0; k < 12; k++) {
        s->n.uid[k] = (uint8_t)(uid_seed * 31 + k * 7);
    }
    s->n.hw_type = 1;
    s->n.hw_rev = 2;
    s->n.fw_major = 0;
    s->n.fw_minor = 3;
    memcpy(regs[i], regs_tmpl, sizeof(regs_tmpl));
    regs[i][0].ptr = &s->brightness;
    s->n.regs = regs[i];
    s->n.reg_count = 3;
    s->n.ctx = s;
    s->n.send = node_send;
    s->n.on_pdo = n_on_pdo;
    s->n.on_nmt = n_on_nmt;
    s->n.on_controller = n_on_ctrl;
    mp_node_init(&s->n, bus.now);
    if (i >= node_count) node_count = i + 1;
}

/* ---------------- vezérlő-alkalmazás ---------------- */

static uint8_t m_nvs_lookup(void *ctx, uint32_t uid32)
{
    (void)ctx;
    for (int i = 0; i < nvs.count; i++) if (nvs.uid32[i] == uid32) return nvs.node[i];
    return 0;
}
static void m_nvs_store(void *ctx, uint32_t uid32, uint8_t node)
{
    (void)ctx;
    nvs.uid32[nvs.count] = uid32;
    nvs.node[nvs.count++] = node;
}
static bool m_nvs_used(void *ctx, uint8_t node)
{
    (void)ctx;
    for (int i = 0; i < nvs.count; i++) if (nvs.node[i] == node) return true;
    return false;
}
static void m_on_event(void *ctx, const mp_module_t *mod, mp_event_t ev)
{
    (void)ctx;
    app.ev[ev]++;
    app.last_ev_node = mod->node_id;
}
static void m_on_pdo(void *ctx, const mp_module_t *mod, uint8_t func, const uint8_t *d, uint8_t len)
{
    (void)ctx; (void)func;
    memcpy(app.pdo, d, len);
    app.pdo_len = len;
    app.pdo_node = mod->node_id;
}
static void m_on_emcy(void *ctx, const mp_module_t *mod, uint16_t code, uint32_t flags)
{
    (void)ctx; (void)mod;
    app.emcy_code = code;
    app.emcy_flags = flags;
}
static void m_on_sdo(void *ctx, const mp_module_t *mod, uint8_t op, uint16_t addr, uint32_t v, uint8_t err)
{
    (void)ctx; (void)mod; (void)op; (void)addr;
    app.sdo_count++;
    app.sdo_err = err;
    app.sdo_value = v;
}

static void master_setup(bool with_nvs)
{
    memset(&master, 0, sizeof(master));
    master.send = master_send;
    if (with_nvs) {
        master.nvs_lookup = m_nvs_lookup;
        master.nvs_store = m_nvs_store;
        master.nvs_node_used = m_nvs_used;
    }
    master.on_event = m_on_event;
    master.on_pdo = m_on_pdo;
    master.on_emcy = m_on_emcy;
    master.on_sdo = m_on_sdo;
    master_on = true;
    mp_master_init(&master, bus.now);
}

static void reset_world(void)
{
    memset(&bus, 0, sizeof(bus));
    memset(&nvs, 0, sizeof(nvs));
    memset(&app, 0, sizeof(app));
    memset(nodes, 0, sizeof(nodes));
    node_count = 0;
    master_on = false;
}

/* SDO szinkronosan a teszthez: kérés, majd vár a válaszra */
static uint8_t sdo_read(uint8_t node, uint16_t addr, uint32_t *v)
{
    int before = app.sdo_count;
    if (!mp_master_read(&master, node, addr, bus.now)) return 0xEE;
    for (int i = 0; i < 200 && app.sdo_count == before; i++) run_ms(1);
    *v = app.sdo_value;
    return app.sdo_err;
}
static uint8_t sdo_write(uint8_t node, uint16_t addr, uint32_t v)
{
    int before = app.sdo_count;
    if (!mp_master_write(&master, node, addr, v, bus.now)) return 0xEE;
    for (int i = 0; i < 200 && app.sdo_count == before; i++) run_ms(1);
    return app.sdo_err;
}

/* ---------------- tesztek ---------------- */

static void test_crc_and_frames(void)
{
    printf("CRC-32 és keretek\n");
    CHECK(mp_crc32("123456789", 9) == 0xCBF43926u); /* a szabványos ellenőrző érték */

    mp_frame_t f;
    mp_hello_t h = {.uid32 = 0xDEADBEEF, .hw_type = 3, .hw_rev = 1, .fw_major = 2, .fw_minor = 7,
                    .proto = MP_PROTO_VERSION, .bootloader = true};
    mp_make_hello(&f, &h);
    CHECK(f.ext && f.id == 0x0EADBEEF && f.len == 8);
    mp_hello_t g;
    CHECK(mp_parse_hello(&f, &g));
    CHECK(g.uid32 == h.uid32 && g.hw_type == 3 && g.hw_rev == 1 && g.fw_major == 2 && g.fw_minor == 7 &&
          g.bootloader && g.proto == MP_PROTO_VERSION);

    uint32_t u;
    uint8_t node;
    mp_make_assign(&f, 0xDEADBEEF, 42);
    CHECK(f.ext && f.id == 0x1EADBEEF);
    CHECK(!mp_parse_hello(&f, &g));
    CHECK(mp_parse_assign(&f, &u, &node) && u == 0xDEADBEEF && node == 42);

    mp_make_hb(&f, 5, MP_STATE_OPERATIONAL, 0x12345678);
    CHECK(!f.ext && f.id == 0x705 && f.len == 5 && f.data[1] == 0x78 && f.data[4] == 0x12);
    mp_make_sdo(&f, MP_FUNC_SDO_RX, 5, MP_SDO_READ, 0x1234, 0, 0);
    CHECK(f.id == 0x605 && f.data[1] == 0x34 && f.data[2] == 0x12);
    CHECK(MP_ID(MP_FUNC_TPDO1, 5) == 0x185 && MP_ID(MP_FUNC_RPDO1, 5) == 0x205 &&
          MP_ID(MP_FUNC_EMCY, 5) == 0x085 && MP_ID(MP_FUNC_SDO_TX, 5) == 0x585);
    CHECK(!mp_make_pdo(&f, MP_FUNC_HB, 5, NULL, 0));
}

static void test_assignment(void)
{
    printf("Címkiosztás három modullal\n");
    reset_world();
    for (int i = 0; i < 3; i++) node_setup(i, (uint8_t)(i + 1));
    master_setup(true);
    run_ms(2000);

    CHECK(master.count == 3);
    CHECK(app.ev[MP_EV_NEW] == 3 && app.ev[MP_EV_ONLINE] == 3 && app.ev[MP_EV_BOOTED] == 3);
    bool seen[4] = {0};
    for (int i = 0; i < 3; i++) {
        uint8_t id = nodes[i].n.node_id;
        CHECK(id >= 1 && id <= 3);
        if (id >= 1 && id <= 3) {
            CHECK(!seen[id]);
            seen[id] = true;
        }
        CHECK(nodes[i].ctrl_found == 1);
        mp_module_t *mod = mp_master_find(&master, id);
        CHECK(mod && mod->uid32 == nodes[i].n.uid32 && mod->online && mod->hw_type == 1 && mod->fw_minor == 3);
    }
    CHECK(nvs.count == 3);

    /* nyugalmi forgalom: 1 s alatt 3 modul-HB + 1 vezérlő-HB */
    int before = bus.frames;
    run_ms(1000);
    CHECK(bus.frames - before == 4);
}

static void test_controller_restart(void)
{
    printf("A vezérlő újraindul: ugyanazok a címek (NVS)\n");
    reset_world();
    for (int i = 0; i < 3; i++) node_setup(i, (uint8_t)(i + 10));
    master_setup(true);
    run_ms(2000);
    uint8_t ids[3];
    for (int i = 0; i < 3; i++) ids[i] = nodes[i].n.node_id;

    /* a vezérlő kiesik 5 s-ra: a modulok megtartják a címüket */
    master_on = false;
    run_ms(5000);
    for (int i = 0; i < 3; i++) {
        CHECK(nodes[i].ctrl_lost == 1);
        CHECK(nodes[i].n.node_id == ids[i]);
    }
    /* újraindul, a RAM-tábla üres, az NVS megvan */
    memset(&app, 0, sizeof(app));
    master_setup(true);
    run_ms(2000);
    CHECK(master.count == 3);
    CHECK(app.ev[MP_EV_NEW] == 0 && app.ev[MP_EV_ONLINE] == 3 && app.ev[MP_EV_BOOTED] == 3);
    for (int i = 0; i < 3; i++) {
        CHECK(nodes[i].n.node_id == ids[i]);
        CHECK(nodes[i].ctrl_found == 2);
    }
}

static void test_lost_reset_comm(void)
{
    printf("A vezérlő RESET_COMM-ja elveszik: az ismeretlen heartbeatre újra kér\n");
    reset_world();
    node_setup(0, 20);
    master_setup(true);
    run_ms(2000);
    uint8_t id = nodes[0].n.node_id;

    /* a vezérlő újraindul, a RESET_COMM elveszik */
    memset(&app, 0, sizeof(app));
    bus.drop_all = true;
    master_setup(true);
    bus.drop_all = false;
    CHECK(master.count == 0);
    run_ms(3000);
    CHECK(master.count == 1);
    CHECK(nodes[0].n.node_id == id);
    CHECK(app.ev[MP_EV_ONLINE] == 1 && app.ev[MP_EV_BOOTED] == 1);
}

static void test_unplug_replug(void)
{
    printf("Modul kihúzása és visszadugása\n");
    reset_world();
    node_setup(0, 30);
    node_setup(1, 31);
    master_setup(true);
    run_ms(2000);
    uint8_t id1 = nodes[1].n.node_id;

    nodes[1].plugged = false;
    run_ms(1900);
    CHECK(app.ev[MP_EV_OFFLINE] == 0); /* az utolsó heartbeattől 3 s – a kihúzás után legkorábban 2 s */
    run_ms(1200);
    CHECK(app.ev[MP_EV_OFFLINE] == 1 && app.last_ev_node == id1);
    CHECK(!mp_master_find(&master, id1)->online);

    /* visszadugás = újraindulás: új HELLO, ugyanaz a cím */
    node_setup(1, 31);
    run_ms(2000);
    CHECK(nodes[1].n.node_id == id1);
    CHECK(app.ev[MP_EV_ONLINE] == 3 && app.ev[MP_EV_BOOTED] == 3);
    CHECK(app.ev[MP_EV_NEW] == 2);
    CHECK(master.count == 2);
}

static void test_registers(void)
{
    printf("Regiszterek olvasása és írása\n");
    reset_world();
    node_setup(0, 40);
    master_setup(true);
    run_ms(2000);
    uint8_t id = nodes[0].n.node_id;
    uint32_t v = 0;

    CHECK(sdo_read(id, MP_REG_UID32, &v) == 0 && v == nodes[0].n.uid32);
    CHECK(sdo_read(id, MP_REG_UID0, &v) == 0 && v == mp_get_u32(&nodes[0].n.uid[0]));
    CHECK(sdo_read(id, MP_REG_UID2, &v) == 0 && v == mp_get_u32(&nodes[0].n.uid[8]));
    CHECK(sdo_read(id, MP_REG_FW_VERSION, &v) == 0 && v == 0x0003);
    CHECK(sdo_read(id, MP_REG_NODE_ID, &v) == 0 && v == id);
    CHECK(sdo_read(id, MP_REG_PROTO_VERSION, &v) == 0 && v == MP_PROTO_VERSION);

    /* ptr-es regiszter */
    CHECK(sdo_write(id, REG_BRIGHTNESS, 1234) == 0 && nodes[0].brightness == 1234);
    CHECK(sdo_read(id, REG_BRIGHTNESS, &v) == 0 && v == 1234);
    CHECK(sdo_write(id, REG_BRIGHTNESS, 70000) == MP_SDO_E_VALUE); /* nem fér 16 bitbe */
    /* függvényes regiszter, értékellenőrzéssel */
    CHECK(sdo_write(id, REG_LIMIT, 12000) == 0 && nodes[0].limit == 12000);
    CHECK(sdo_write(id, REG_LIMIT, 20000) == MP_SDO_E_VALUE && nodes[0].limit == 12000);
    CHECK(sdo_read(id, REG_LIMIT, &v) == 0 && v == 12000);
    /* hibák */
    CHECK(sdo_read(id, REG_RO, &v) == 0 && v == 0xCAFEBABE);
    CHECK(sdo_write(id, REG_RO, 1) == MP_SDO_E_READ_ONLY);
    CHECK(sdo_write(id, MP_REG_UID32, 1) == MP_SDO_E_READ_ONLY);
    CHECK(sdo_read(id, 0x7777, &v) == MP_SDO_E_NO_REG);
    CHECK(sdo_write(id, MP_REG_HB_PERIOD, 50) == MP_SDO_E_VALUE);
    CHECK(sdo_write(id, MP_REG_HB_PERIOD, 500) == 0 && nodes[0].n.hb_period_ms == 500);

    /* egyszerre csak egy kérés modulonként */
    CHECK(mp_master_read(&master, id, MP_REG_HW_TYPE, bus.now));
    CHECK(!mp_master_read(&master, id, MP_REG_HW_REV, bus.now));
    run_ms(5);
    CHECK(app.sdo_err == 0 && app.sdo_value == 1);

    /* nem válaszoló modul: időtúllépés */
    CHECK(mp_master_read(&master, id, MP_REG_HW_TYPE, bus.now));
    nodes[0].plugged = false;
    run_ms(MP_SDO_TIMEOUT_MS + 5);
    CHECK(app.sdo_err == MP_SDO_E_TIMEOUT);
}

static void test_pdo_nmt_errors(void)
{
    printf("PDO, NMT, hibabitek és EMCY\n");
    reset_world();
    node_setup(0, 50);
    node_setup(1, 51);
    master_setup(true);
    run_ms(2000);
    uint8_t id0 = nodes[0].n.node_id, id1 = nodes[1].n.node_id;

    uint8_t cmd[3] = {0x01, 0xFF, 0x80};
    CHECK(mp_master_send_rpdo(&master, id0, 1, cmd, 3));
    run_ms(1);
    CHECK(nodes[0].last_pdo_len == 3 && nodes[0].last_pdo_func == MP_FUNC_RPDO1 && nodes[0].last_pdo[2] == 0x80);
    CHECK(nodes[1].last_pdo_len == 0); /* a másik modul nem kapta meg */

    uint8_t st[2] = {0xAA, 0x55};
    CHECK(mp_node_send_tpdo(&nodes[1].n, 1, st, 2));
    run_ms(1);
    CHECK(app.pdo_len == 2 && app.pdo_node == id1 && app.pdo[0] == 0xAA);

    mp_master_nmt(&master, MP_NMT_IDENTIFY, id1, 5);
    run_ms(1);
    CHECK(nodes[1].last_nmt_cmd == MP_NMT_IDENTIFY && nodes[1].last_nmt_arg == 5);
    CHECK(nodes[0].last_nmt_cmd == 0);

    /* hibabit: azonnali EMCY + heartbeat → MP_EV_ERRORS */
    int errs = app.ev[MP_EV_ERRORS];
    mp_node_set_errors(&nodes[0].n, MP_ERR_FUSE, 0, MP_EMCY_FUSE);
    run_ms(1);
    CHECK(app.emcy_code == MP_EMCY_FUSE && app.emcy_flags == MP_ERR_FUSE);
    CHECK(app.ev[MP_EV_ERRORS] == errs + 1);
    CHECK(mp_master_find(&master, id0)->err_flags == MP_ERR_FUSE);
    /* törlés regiszterírással (W1C) */
    CHECK(sdo_write(id0, MP_REG_ERROR_FLAGS, MP_ERR_FUSE) == 0);
    run_ms(1);
    CHECK(nodes[0].n.err_flags == 0 && app.emcy_code == MP_EMCY_NONE);
    CHECK(mp_master_find(&master, id0)->err_flags == 0);

    /* RESET_COMM egy modulnak: újra bejelentkezik, ugyanaz a cím, BOOTED */
    int booted = app.ev[MP_EV_BOOTED];
    mp_master_nmt(&master, MP_NMT_RESET_COMM, id1, 0);
    run_ms(1);
    CHECK(nodes[1].n.node_id == 0 && nodes[0].n.node_id == id0);
    run_ms(2000);
    CHECK(nodes[1].n.node_id == id1 && app.ev[MP_EV_BOOTED] == booted + 1);
}

static void test_many_and_no_nvs(void)
{
    printf("Nyolc modul NVS nélkül, egyszerre indulva\n");
    reset_world();
    for (int i = 0; i < MAX_NODES; i++) node_setup(i, (uint8_t)(100 + i));
    master_setup(false);
    run_ms(3000);
    CHECK(master.count == MAX_NODES);
    CHECK(app.ev[MP_EV_ONLINE] == MAX_NODES);
    for (int i = 0; i < MAX_NODES; i++) CHECK(nodes[i].n.node_id != 0);
}

static void test_timer_wrap(void)
{
    printf("A ms-számláló átfordulása\n");
    reset_world();
    bus.now = 0xFFFFF000u; /* ~4 s múlva fordul át */
    node_setup(0, 60);
    master_setup(true);
    run_ms(10000);
    CHECK(nodes[0].n.node_id != 0);
    CHECK(app.ev[MP_EV_ONLINE] == 1 && app.ev[MP_EV_OFFLINE] == 0);
}

static void test_led_frames(void)
{
    printf("LED-modul: érzeti görbe és inverze, RPDO1, TPDO1, TPDO2\n");
    int inv_bad = 0;
    for (uint32_t i = 1; i <= 65535; i += 7) {
        uint16_t back = mp_led_light_to_u16(mp_led_p_to_light((float)i / 65535.0f));
        if (abs((int)back - (int)i) > 1) inv_bad++;
    }
    CHECK(inv_bad == 0);
    CHECK(mp_led_light_to_u16(0.0f) == 0 && mp_led_light_to_u16(1.0f) == 65535 && mp_led_light_to_u16(1e-9f) == 1);
    uint8_t d[8], len = 0;
    mp_led_cmd_t c = {.first = 0, .count = 3, .transition = 5, .level = {65535, 1000, 0}};
    CHECK(mp_led_encode_cmd(&c, d, &len) && len == 8);
    CHECK(d[0] == (0 | (2 << 3)) && d[1] == 5 && d[2] == 0xFF && d[3] == 0xFF && d[4] == 0xE8 && d[5] == 0x03);
    mp_led_cmd_t e;
    CHECK(mp_led_decode_cmd(d, len, &e) && e.first == 0 && e.count == 3 && e.transition == 5 &&
          e.level[0] == 65535 && e.level[1] == 1000 && e.level[2] == 0);

    mp_led_cmd_t cct = {.first = 4, .count = 2, .transition = MP_LED_TRANSITION_REG, .level = {30000, 12000, 0}};
    CHECK(mp_led_encode_cmd(&cct, d, &len) && len == 6);
    CHECK(mp_led_decode_cmd(d, len, &e) && e.first == 4 && e.count == 2 && e.transition == 255 &&
          e.level[1] == 12000 && e.level[2] == 0);

    /* érvénytelenek: túllóg a 6. csatornán, 0 vagy 4 csatorna, rossz hossz, fenntartott bit */
    mp_led_cmd_t bad = {.first = 5, .count = 2};
    CHECK(!mp_led_encode_cmd(&bad, d, &len));
    bad.first = 0; bad.count = 0;
    CHECK(!mp_led_encode_cmd(&bad, d, &len));
    bad.count = 4;
    CHECK(!mp_led_encode_cmd(&bad, d, &len));
    mp_led_encode_cmd(&c, d, &len);
    CHECK(!mp_led_decode_cmd(d, 6, &e));
    d[0] |= 0x80;
    CHECK(!mp_led_decode_cmd(d, 8, &e));
    uint8_t over[4] = {(uint8_t)(5 | (1 << 3)), 0, 0, 0}; /* 5. + 2 csatorna */
    CHECK(!mp_led_decode_cmd(over, 6, &e));

    mp_led_status_t st = {.ch = {MP_LED_ST_ON, 0, MP_LED_ST_NO_LOAD, MP_LED_ST_FUSE, 0, MP_LED_ST_FET_SHORT},
                          .flags = MP_LED_F_CONFIGURED};
    mp_led_status_t st2;
    mp_led_encode_status(&st, d, &len);
    CHECK(len == 7 && mp_led_decode_status(d, len, &st2) && memcmp(&st, &st2, sizeof(st)) == 0);

    mp_led_meas_t m = {.current_ma = 14250, .rail_mv = 23950, .vin_mv = 24010, .temp = -125};
    mp_led_meas_t m2;
    mp_led_encode_meas(&m, d, &len);
    CHECK(len == 8 && mp_led_decode_meas(d, len, &m2) && m2.current_ma == 14250 && m2.rail_mv == 23950 &&
          m2.vin_mv == 24010 && m2.temp == -125);

    /* végig a buszon: a vezérlő RGB-parancsa a modulhoz, a modul állapota vissza */
    reset_world();
    node_setup(0, 70);
    master_setup(true);
    run_ms(2000);
    uint8_t id = nodes[0].n.node_id;
    mp_led_encode_cmd(&c, d, &len);
    CHECK(mp_master_send_rpdo(&master, id, 1, d, len));
    run_ms(1);
    CHECK(nodes[0].last_pdo_func == MP_FUNC_RPDO1 && mp_led_decode_cmd(nodes[0].last_pdo, nodes[0].last_pdo_len, &e));
    CHECK(e.level[0] == 65535 && e.level[1] == 1000);
    mp_led_encode_status(&st, d, &len);
    CHECK(mp_node_send_tpdo(&nodes[0].n, 1, d, len));
    run_ms(1);
    CHECK(mp_led_decode_status(app.pdo, app.pdo_len, &st2) && st2.ch[3] == MP_LED_ST_FUSE);
}

int main(void)
{
    test_crc_and_frames();
    test_assignment();
    test_controller_restart();
    test_lost_reset_comm();
    test_unplug_replug();
    test_registers();
    test_pdo_nmt_errors();
    test_many_and_no_nvs();
    test_timer_wrap();
    test_led_frames();
    printf("\n%d ellenőrzés, %d hiba\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
