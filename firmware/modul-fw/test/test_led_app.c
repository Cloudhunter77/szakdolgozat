/*
 * LED-modul alkalmazás – integrációs teszt: egy vezérlő (mp_master) és két virtuális LED-modul (led_app)
 * szimulált CAN-buszon, 1 ms-os lépésekkel. A vezérlő úgy viselkedik, ahogy a C6-on fog: BOOTED után
 * leküldi a beállítást (D128), aztán parancsokat ad.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "led_app.h"
#include "mp_master.h"
#include "mp_regs.h"
#include "test.h"

#define N_MOD 2
#define QLEN 512

static struct {
    mp_frame_t f[QLEN];
    int from[QLEN];
    int head, tail;
    uint32_t now;
} bus;

typedef struct {
    led_app_t app;
    bool plugged;
    int idx;
    uint16_t trip_ma;
    int rearms, identify_s, resets;
} vmod_t;

static vmod_t mods[N_MOD];
static mp_master_t m;

/* amit a vezérlő látott */
static struct {
    int booted, online, tpdo1, tpdo2, emcy;
    mp_led_status_t status[128];
    mp_led_meas_t meas[128];
    uint16_t emcy_code;
    int sdo_done;
    uint8_t sdo_err;
    uint32_t sdo_val;
} ctl;

static bool push(int from, const mp_frame_t *f)
{
    int next = (bus.tail + 1) % QLEN;
    if (next == bus.head) return false;
    bus.f[bus.tail] = *f;
    bus.from[bus.tail] = from;
    bus.tail = next;
    return true;
}

static bool mod_send(void *ctx, const mp_frame_t *f)
{
    vmod_t *v = ctx;
    return v->plugged ? push(v->idx, f) : true;
}
static void mod_trip(void *ctx, uint16_t ma) { ((vmod_t *)ctx)->trip_ma = ma; }
static void mod_rearm(void *ctx) { ((vmod_t *)ctx)->rearms++; }
static void mod_identify(void *ctx, uint8_t s) { ((vmod_t *)ctx)->identify_s = s; }
static void mod_reset(void *ctx) { ((vmod_t *)ctx)->resets++; }

static bool m_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(-1, f); }

static void run(uint32_t ms)
{
    while (ms--) {
        bus.now++;
        mp_master_tick(&m, bus.now);
        for (int i = 0; i < N_MOD; i++) {
            if (mods[i].plugged) led_app_tick(&mods[i].app, bus.now);
        }
        while (bus.head != bus.tail) {
            mp_frame_t f = bus.f[bus.head];
            int from = bus.from[bus.head];
            bus.head = (bus.head + 1) % QLEN;
            if (from != -1) mp_master_rx(&m, &f, bus.now);
            for (int i = 0; i < N_MOD; i++) {
                if (i != from && mods[i].plugged) led_app_rx(&mods[i].app, &f, bus.now);
            }
        }
    }
}

/* ---- a vezérlő alkalmazása ---- */

static void on_event(void *ctx, const mp_module_t *mod, mp_event_t ev)
{
    (void)ctx; (void)mod;
    if (ev == MP_EV_BOOTED) ctl.booted++;
    if (ev == MP_EV_ONLINE) ctl.online++;
}
static void on_pdo(void *ctx, const mp_module_t *mod, uint8_t func, const uint8_t *d, uint8_t len)
{
    (void)ctx;
    if (func == MP_FUNC_TPDO1 && mp_led_decode_status(d, len, &ctl.status[mod->node_id])) ctl.tpdo1++;
    if (func == MP_FUNC_TPDO2 && mp_led_decode_meas(d, len, &ctl.meas[mod->node_id])) ctl.tpdo2++;
}
static void on_emcy(void *ctx, const mp_module_t *mod, uint16_t code, uint32_t flags)
{
    (void)ctx; (void)mod; (void)flags;
    ctl.emcy++;
    ctl.emcy_code = code;
}
static void on_sdo(void *ctx, const mp_module_t *mod, uint8_t op, uint16_t addr, uint32_t v, uint8_t err)
{
    (void)ctx; (void)mod; (void)op; (void)addr;
    ctl.sdo_done++;
    ctl.sdo_err = err;
    ctl.sdo_val = v;
}

static uint8_t wr(uint8_t node, uint16_t addr, uint32_t v)
{
    int before = ctl.sdo_done;
    if (!mp_master_write(&m, node, addr, v, bus.now)) return 0xEE;
    for (int i = 0; i < 200 && ctl.sdo_done == before; i++) run(1);
    return ctl.sdo_err;
}
static uint8_t rd(uint8_t node, uint16_t addr, uint32_t *v)
{
    int before = ctl.sdo_done;
    if (!mp_master_read(&m, node, addr, bus.now)) return 0xEE;
    for (int i = 0; i < 200 && ctl.sdo_done == before; i++) run(1);
    *v = ctl.sdo_val;
    return ctl.sdo_err;
}

static bool cmd(uint8_t node, uint8_t first, uint8_t count, uint8_t tr, uint16_t l0, uint16_t l1, uint16_t l2)
{
    mp_led_cmd_t c = {.first = first, .count = count, .transition = tr, .level = {l0, l1, l2}};
    uint8_t d[8], len;
    return mp_led_encode_cmd(&c, d, &len) && mp_master_send_rpdo(&m, node, 1, d, len);
}

/* a beállítás leküldése, ahogy a vezérlő BOOTED után teszi (D128) */
static void configure(uint8_t node, uint16_t limit, uint16_t ch_max)
{
    CHECK(wr(node, MP_REG_LED_CURRENT_LIMIT, limit) == 0);
    for (uint16_t ch = 0; ch < LED_CH; ch++) CHECK(wr(node, (uint16_t)(MP_REG_LED_CH_MAX + ch), ch_max) == 0);
    CHECK(wr(node, MP_REG_LED_BLOCK_FUSE + 2, 4000) == 0);
    CHECK(wr(node, MP_REG_LED_CONFIGURED, 1) == 0);
}

static void setup(void)
{
    memset(&bus, 0, sizeof(bus));
    memset(&ctl, 0, sizeof(ctl));
    memset(&m, 0, sizeof(m));
    for (int i = 0; i < N_MOD; i++) {
        vmod_t *v = &mods[i];
        memset(v, 0, sizeof(*v));
        v->idx = i;
        v->plugged = true;
        v->app.hw = (led_app_hw_t){.ctx = v, .can_send = mod_send, .set_trip_ma = mod_trip, .rearm = mod_rearm,
                                   .identify = mod_identify, .reset = mod_reset};
        uint8_t uid[12];
        for (int k = 0; k < 12; k++) uid[k] = (uint8_t)(0x40 + i * 17 + k);
        led_app_init(&v->app, uid, 1, 3200, bus.now);
    }
    m.send = m_send;
    m.on_event = on_event;
    m.on_pdo = on_pdo;
    m.on_emcy = on_emcy;
    m.on_sdo = on_sdo;
    mp_master_init(&m, bus.now);
}

static void test_boot_and_config(void)
{
    printf("Indulás, címkiosztás, beállítás (D128)\n");
    setup();
    run(2000);
    CHECK(ctl.booted == N_MOD && ctl.online == N_MOD);
    uint8_t n0 = mods[0].app.node.node_id;
    CHECK(n0 != 0);
    CHECK(mods[0].trip_ma == LED_APP_DEFAULT_TRIP_MA);
    CHECK(ctl.tpdo1 >= N_MOD && !(ctl.status[n0].flags & MP_LED_F_CONFIGURED));
    CHECK(ctl.tpdo2 >= N_MOD); /* az első mérés a cím után azonnal */
    uint32_t v;
    CHECK(rd(n0, MP_REG_HW_TYPE, &v) == 0 && v == MP_HW_TYPE_LED);
    CHECK(rd(n0, MP_REG_LED_CHANNELS, &v) == 0 && v == 6);

    /* beállítás előtt a parancs nem kapcsol be semmit */
    CHECK(cmd(n0, 0, 3, 0, 65535, 65535, 65535));
    run(10);
    CHECK(!led_any_on(&mods[0].app.eng));

    configure(n0, 9000, 4000);
    run(5);
    CHECK(ctl.status[n0].flags & MP_LED_F_CONFIGURED);
    CHECK(led_any_on(&mods[0].app.eng)); /* a korábbi célérték most érvényesül */

    /* rossz értékek */
    CHECK(wr(n0, MP_REG_LED_CURRENT_LIMIT, 20000) == MP_SDO_E_VALUE);
    CHECK(wr(n0, MP_REG_LED_CH_MAX + 0, 12000) == MP_SDO_E_VALUE);
    CHECK(wr(n0, MP_REG_LED_TRIP, 500) == MP_SDO_E_VALUE);
    CHECK(wr(n0, MP_REG_LED_TRIP, 16000) == 0 && mods[0].trip_ma == 16000);
    CHECK(wr(n0, MP_REG_LED_CH_LEVEL, 1) == MP_SDO_E_READ_ONLY);
    CHECK(wr(n0, MP_REG_LED_CHANNELS, 1) == MP_SDO_E_READ_ONLY);
}

static void test_rgb_and_limit(void)
{
    printf("RGB-parancs átmenettel, áramkorlát a TPDO1-ben\n");
    setup();
    run(2000);
    uint8_t n0 = mods[0].app.node.node_id, n1 = mods[1].app.node.node_id;
    configure(n0, 9000, 4000);
    CHECK(cmd(n0, 0, 3, 10, 65535, 65535, 65535)); /* 1 s */
    run(500);
    uint32_t v;
    CHECK(rd(n0, MP_REG_LED_CH_LEVEL + 1, &v) == 0 && fabs((double)v - 32768.0) < 400.0);
    run(600);
    CHECK(rd(n0, MP_REG_LED_CH_LEVEL + 0, &v) == 0 && v == 65535);
    /* 3 × 4 A = 12 A > 9 A → korlátozva, és a vezérlő ezt látja */
    CHECK((ctl.status[n0].ch[0] & (MP_LED_ST_ON | MP_LED_ST_LIMITED)) == (MP_LED_ST_ON | MP_LED_ST_LIMITED));
    CHECK(fabsf(mods[0].app.eng.k - 0.75f) < 0.001f);
    /* a másik modul nem kapott semmit */
    CHECK(!led_any_on(&mods[1].app.eng));
    (void)n1;

    /* a 3. blokk biztosítéka 4 A → 3 A: a CH5–6 két 4 A-es csatornája együtt 8 A lenne; RMS: 8 A · √k = 3 A */
    CHECK(cmd(n0, 0, 3, 0, 0, 0, 0));
    CHECK(cmd(n0, 4, 2, 0, 65535, 65535, 0));
    run(5);
    CHECK(fabsf(mods[0].app.eng.k - (3.0f / 8.0f) * (3.0f / 8.0f)) < 0.001f);
}

static void test_trip(void)
{
    printf("Túláram-lekapcsolás: EMCY, hiba-állapot, új parancs engedélyez (D129)\n");
    setup();
    run(2000);
    uint8_t n0 = mods[0].app.node.node_id;
    configure(n0, 15000, 0);
    CHECK(cmd(n0, 0, 2, 0, 50000, 50000, 0));
    run(10);
    CHECK(led_any_on(&mods[0].app.eng));

    led_app_on_break(&mods[0].app); /* a break-megszakítás */
    run(5);
    CHECK(!led_any_on(&mods[0].app.eng));
    CHECK(ctl.emcy_code == MP_EMCY_OVERCURRENT);
    mp_module_t *mod = mp_master_find(&m, n0);
    CHECK(mod && mod->state == MP_STATE_ERROR && (mod->err_flags & MP_ERR_OVERCURRENT));
    CHECK(ctl.status[n0].flags & MP_LED_F_TRIPPED);
    run(3000);
    CHECK(!led_any_on(&mods[0].app.eng)); /* magától nem kapcsol vissza */

    CHECK(cmd(n0, 0, 1, 0, 30000, 0, 0));
    run(5);
    CHECK(led_any_on(&mods[0].app.eng) && mods[0].rearms == 1);
    CHECK(mod->state == MP_STATE_OPERATIONAL);
    CHECK(!(ctl.status[n0].flags & MP_LED_F_TRIPPED));
    CHECK(mod->err_flags & MP_ERR_OVERCURRENT); /* a hibabit a vezérlő törléséig megmarad */
    CHECK(wr(n0, MP_REG_ERROR_FLAGS, MP_ERR_OVERCURRENT) == 0);
    run(2);
    CHECK(!(mod->err_flags & MP_ERR_OVERCURRENT));
}

static void test_meas_and_diag(void)
{
    printf("Mérések (TPDO2) ütemezése, kiégett biztosíték → EMCY\n");
    setup();
    run(2000);
    uint8_t n0 = mods[0].app.node.node_id;
    configure(n0, 15000, 0);
    mp_led_meas_t meas = {.current_ma = 0, .rail_mv = 24000, .vin_mv = 24100, .temp = 312};
    led_app_set_meas(&mods[0].app, &meas);

    /* KI: 60 s-onként */
    int before = ctl.tpdo2;
    run(30000);
    int off_cnt = ctl.tpdo2 - before;
    CHECK(off_cnt <= N_MOD + 1);

    /* BE: azonnal egy, utána 5 s-onként */
    meas.current_ma = 2500;
    led_app_set_meas(&mods[0].app, &meas);
    before = ctl.tpdo2;
    CHECK(cmd(n0, 0, 1, 0, 40000, 0, 0));
    run(20);
    CHECK(ctl.tpdo2 == before + 1);
    CHECK(ctl.meas[n0].current_ma == 2500 && ctl.meas[n0].temp == 312 && ctl.meas[n0].vin_mv == 24100);
    before = ctl.tpdo2;
    run(20000);
    int on_cnt = 0;
    on_cnt = ctl.tpdo2 - before; /* a 0. modul 4, a másik (KI) legfeljebb 1 */
    CHECK(on_cnt >= 4 && on_cnt <= 5);

    /* a 2. blokk (CH3–4) biztosítéka kiég: mindkét drain ~0 V, KI állapotban */
    uint16_t d[LED_CH] = {0, 21000, 30, 25, 21000, 21000};
    int emcy = ctl.emcy;
    led_app_set_drains(&mods[0].app, d);
    run(5);
    CHECK(ctl.emcy == emcy + 1 && ctl.emcy_code == MP_EMCY_FUSE);
    CHECK(ctl.status[n0].ch[2] & MP_LED_ST_FUSE);
    mp_module_t *mod = mp_master_find(&m, n0);
    CHECK(mod->err_flags & MP_ERR_FUSE);
    /* kicserélték */
    d[2] = d[3] = 21000;
    led_app_set_drains(&mods[0].app, d);
    run(5);
    CHECK(!(mod->err_flags & MP_ERR_FUSE) && ctl.emcy_code == MP_EMCY_NONE);
}

static void test_nmt_and_reboot(void)
{
    printf("Azonosítás (NMT), a modul újraindul → a vezérlő újra beállítja\n");
    setup();
    run(2000);
    uint8_t n1 = mods[1].app.node.node_id;
    mp_master_nmt(&m, MP_NMT_IDENTIFY, n1, 10);
    run(2);
    CHECK(mods[1].identify_s == 10 && mods[0].identify_s == 0);
    mp_master_nmt(&m, MP_NMT_RESET_NODE, n1, 0);
    run(2);
    CHECK(mods[1].resets == 1);

    /* újraindulás: a beállítás elveszett (RAM), BOOTED → a vezérlő leküldi */
    configure(n1, 12000, 2000);
    int booted = ctl.booted;
    uint8_t uid[12];
    memcpy(uid, mods[1].app.node.uid, 12);
    led_app_init(&mods[1].app, uid, 1, 3200, bus.now);
    CHECK(!mods[1].app.eng.cfg.configured);
    run(2000);
    CHECK(ctl.booted == booted + 1 && mods[1].app.node.node_id == n1);
    configure(n1, 12000, 2000);
    CHECK(mods[1].app.eng.cfg.configured && mods[1].app.eng.cfg.current_limit_ma == 12000);
}

int main(void)
{
    test_boot_and_config();
    test_rgb_and_limit();
    test_trip();
    test_meas_and_diag();
    test_nmt_and_reboot();
    return test_summary();
}
