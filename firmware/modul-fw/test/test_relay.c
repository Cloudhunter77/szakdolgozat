/*
 * Relémodul – a motor egységtesztjei és az alkalmazás a vezérlővel (szimulált busz).
 */
#include <stdio.h>
#include <string.h>

#include "mp_master.h"
#include "mp_regs.h"
#include "relay_app.h"
#include "test.h"

static relay_engine_t e;

static void ms(uint32_t n)
{
    while (n--) relay_tick(&e, 1);
}

static void cmd(uint8_t mask, uint8_t values, uint16_t on_ds)
{
    mp_relay_cmd_t c = {.mask = mask, .values = values, .on_time_ds = on_ds};
    relay_cmd(&e, &c);
}

static void test_frames(void)
{
    printf("Relé-keretek\n");
    uint8_t d[8], len;
    mp_relay_cmd_t c = {.mask = 0x05, .values = 0x04, .on_time_ds = 0}, c2;
    CHECK(mp_relay_encode_cmd(&c, d, &len) && len == 2 && d[0] == 0x05 && d[1] == 0x04);
    CHECK(mp_relay_decode_cmd(d, len, &c2) && c2.mask == 5 && c2.values == 4 && c2.on_time_ds == 0);
    c.on_time_ds = 15;
    CHECK(mp_relay_encode_cmd(&c, d, &len) && len == 4);
    CHECK(mp_relay_decode_cmd(d, len, &c2) && c2.on_time_ds == 15);
    c.values = 0x02; /* a maszkon kívüli bit */
    CHECK(!mp_relay_encode_cmd(&c, d, &len));
    c.mask = 0x10;
    c.values = 0;
    CHECK(!mp_relay_encode_cmd(&c, d, &len));
    uint8_t bad[2] = {0x01, 0x03};
    CHECK(!mp_relay_decode_cmd(bad, 2, &c2));
}

static void test_basic(void)
{
    printf("Alapműködés: beállítás nélkül KI, utána kapcsol\n");
    relay_init(&e);
    cmd(0x0F, 0x0F, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0); /* D128 */
    e.configured = true;
    ms(1);
    CHECK(relay_outputs(&e) == 0x0F);
    cmd(0x02, 0x00, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0x0D);
    CHECK(e.switches[0] == 1 && e.switches[1] == 1);
}

static void test_interlock(void)
{
    printf("Reteszelt pár: irányváltás holtidővel, kettő egyszerre soha\n");
    relay_init(&e);
    e.configured = true;
    e.interlock = 0x01; /* K1–K2 */
    cmd(0x01, 0x01, 0); /* fel */
    ms(1);
    CHECK(relay_outputs(&e) == 0x01);
    cmd(0x02, 0x02, 0); /* le: a K1 azonnal KI, a K2 a holtidő után */
    ms(1);
    CHECK(relay_outputs(&e) == 0x00);
    mp_relay_status_t s;
    relay_get_status(&e, &s);
    CHECK((s.flags & MP_RELAY_F_WAITING) && s.requested == 0x02);
    ms(RELAY_DEFAULT_DEADTIME_MS - 10);
    CHECK(relay_outputs(&e) == 0x00);
    ms(20);
    CHECK(relay_outputs(&e) == 0x02);
    relay_get_status(&e, &s);
    CHECK(!(s.flags & MP_RELAY_F_WAITING));

    /* mindkettő egy parancsban: elutasítva, marad, ami volt */
    cmd(0x03, 0x03, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0x02);
    relay_get_status(&e, &s);
    CHECK(s.flags & MP_RELAY_F_INTERLOCK);
    /* egy következő parancs törli a flaget */
    cmd(0x03, 0x00, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0);
    relay_get_status(&e, &s);
    CHECK(!(s.flags & MP_RELAY_F_INTERLOCK));

    /* minden lépésben: a pár sosem egyszerre BE */
    int both = 0;
    for (int i = 0; i < 2000; i++) {
        if (i % 97 == 0) cmd(0x01, 0x01, 0);
        if (i % 131 == 0) cmd(0x02, 0x02, 0);
        relay_tick(&e, 1);
        if ((relay_outputs(&e) & 0x03) == 0x03) both++;
    }
    CHECK(both == 0);

    /* a reteszelést utólag kapcsolják be, mindkettő BE: a biztonságos állapot KI */
    relay_init(&e);
    e.configured = true;
    cmd(0x03, 0x03, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0x03);
    e.interlock = 0x01;
    ms(1);
    CHECK(relay_outputs(&e) == 0x00 && e.req == 0);

    /* a nem reteszelt pár (K3–K4) nem érintett */
    relay_init(&e);
    e.configured = true;
    e.interlock = 0x01;
    cmd(0x0C, 0x0C, 0);
    ms(1);
    CHECK(relay_outputs(&e) == 0x0C);
}

static void test_timeouts(void)
{
    printf("Leghosszabb BE-idő (redőny) és impulzus (kapunyitó)\n");
    relay_init(&e);
    e.configured = true;
    e.max_on_ms[0] = 35000;
    cmd(0x01, 0x01, 0);
    ms(34990);
    CHECK(relay_outputs(&e) == 0x01);
    ms(20);
    CHECK(relay_outputs(&e) == 0x00 && e.req == 0);
    mp_relay_status_t s;
    relay_get_status(&e, &s);
    CHECK(s.flags & MP_RELAY_F_TIMEOUT);

    /* impulzus: 1,5 s BE, aztán magától KI; egy új BE-parancs újraindítja */
    cmd(0x08, 0x08, 15);
    ms(1000);
    CHECK(relay_outputs(&e) & 0x08);
    cmd(0x08, 0x08, 15);
    ms(1000);
    CHECK(relay_outputs(&e) & 0x08);
    ms(600);
    CHECK(!(relay_outputs(&e) & 0x08));
    /* impulzus után sima BE: már nincs időkorlát */
    cmd(0x08, 0x08, 0);
    ms(5000);
    CHECK(relay_outputs(&e) & 0x08);
}

/* ---- az alkalmazás a vezérlővel ---- */

static struct {
    mp_frame_t q[256];
    int from[256];
    int head, tail;
    uint32_t now;
} bus;
static relay_app_t ra;
static mp_master_t m;
static uint8_t hw_out = 0xFF;
static mp_relay_status_t seen;
static int seen_n, sdo_done;
static uint8_t sdo_err;
static uint16_t emcy_code;

static bool push(int from, const mp_frame_t *f)
{
    int nx = (bus.tail + 1) % 256;
    if (nx == bus.head) return false;
    bus.q[bus.tail] = *f;
    bus.from[bus.tail] = from;
    bus.tail = nx;
    return true;
}
static bool ra_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(0, f); }
static bool m_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(-1, f); }
static void ra_out(void *ctx, uint8_t mask) { (void)ctx; hw_out = mask; }
static void m_pdo(void *ctx, const mp_module_t *mod, uint8_t func, const uint8_t *d, uint8_t len)
{
    (void)ctx; (void)mod;
    if (func == MP_FUNC_TPDO1 && mp_relay_decode_status(d, len, &seen)) seen_n++;
}
static void m_sdo(void *ctx, const mp_module_t *mod, uint8_t op, uint16_t a, uint32_t v, uint8_t err)
{
    (void)ctx; (void)mod; (void)op; (void)a; (void)v;
    sdo_done++;
    sdo_err = err;
}
static void m_emcy(void *ctx, const mp_module_t *mod, uint16_t code, uint32_t fl)
{
    (void)ctx; (void)mod; (void)fl;
    emcy_code = code;
}

static void run(uint32_t n)
{
    while (n--) {
        bus.now++;
        mp_master_tick(&m, bus.now);
        relay_app_tick(&ra, bus.now);
        while (bus.head != bus.tail) {
            mp_frame_t f = bus.q[bus.head];
            int from = bus.from[bus.head];
            bus.head = (bus.head + 1) % 256;
            if (from == -1) relay_app_rx(&ra, &f, bus.now);
            else mp_master_rx(&m, &f, bus.now);
        }
    }
}

static uint8_t wr(uint8_t node, uint16_t addr, uint32_t v)
{
    int b = sdo_done;
    if (!mp_master_write(&m, node, addr, v, bus.now)) return 0xEE;
    for (int i = 0; i < 200 && sdo_done == b; i++) run(1);
    return sdo_err;
}

static void test_app(void)
{
    printf("Relémodul a vezérlővel: beállítás, parancs, állapot, tekercsfeszültség\n");
    memset(&bus, 0, sizeof(bus));
    ra.hw = (relay_app_hw_t){.can_send = ra_send, .set_outputs = ra_out};
    uint8_t uid[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
    relay_app_init(&ra, uid, MP_HW_TYPE_RELAY_24V, 1, bus.now);
    CHECK(hw_out == 0);
    memset(&m, 0, sizeof(m));
    m.send = m_send;
    m.on_pdo = m_pdo;
    m.on_sdo = m_sdo;
    m.on_emcy = m_emcy;
    mp_master_init(&m, bus.now);
    run(2000);
    uint8_t n = ra.node.node_id;
    CHECK(n != 0 && m.count == 1 && m.modules[0].hw_type == MP_HW_TYPE_RELAY_24V);
    CHECK(seen_n >= 1 && !(seen.flags & MP_RELAY_F_CONFIGURED));

    CHECK(wr(n, MP_REG_RELAY_INTERLOCK, 1) == 0);
    CHECK(wr(n, MP_REG_RELAY_MAX_ON + 0, 35000) == 0);
    CHECK(wr(n, MP_REG_RELAY_MAX_ON + 1, 35000) == 0);
    CHECK(wr(n, MP_REG_RELAY_DEADTIME, 20) == MP_SDO_E_VALUE);
    CHECK(wr(n, MP_REG_RELAY_INTERLOCK, 9) == MP_SDO_E_VALUE);
    CHECK(wr(n, MP_REG_RELAY_CONFIGURED, 1) == 0);
    run(2);
    CHECK(seen.flags & MP_RELAY_F_CONFIGURED);

    mp_relay_cmd_t c = {.mask = 0x01, .values = 0x01};
    uint8_t d[8], len;
    mp_relay_encode_cmd(&c, d, &len);
    CHECK(mp_master_send_rpdo(&m, n, 1, d, len));
    run(2);
    CHECK(hw_out == 0x01 && seen.state == 0x01);

    /* a vezérlő kiesik: a relé marad (D22), de a 35 s-os korlát akkor is lekapcsol */
    run(36000);
    CHECK(hw_out == 0x00 && (seen.flags & MP_RELAY_F_TIMEOUT));

    /* kevés tekercsfeszültség → hibabit + EMCY */
    relay_app_set_vin(&ra, 15000);
    run(2);
    CHECK((m.modules[0].err_flags & MP_ERR_VIN_LOW) && emcy_code == MP_EMCY_VOLTAGE);
    CHECK(seen.flags & MP_RELAY_F_NO_COIL_V);
    relay_app_set_vin(&ra, 24000);
    run(2);
    CHECK(!(m.modules[0].err_flags & MP_ERR_VIN_LOW));
}

int main(void)
{
    test_frames();
    test_basic();
    test_interlock();
    test_timeouts();
    test_app();
    return test_summary();
}
