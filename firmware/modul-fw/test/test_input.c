/*
 * Bemeneti modul – a pergésmentesítés egységtesztjei és az alkalmazás a vezérlővel (szimulált busz).
 */
#include <stdio.h>
#include <string.h>

#include "input_app.h"
#include "mp_master.h"
#include "mp_regs.h"
#include "test.h"

static input_engine_t e;

static void sample(uint8_t raw, uint32_t n)
{
    while (n--) input_sample(&e, raw, 1);
}

static void test_frames(void)
{
    printf("Bemeneti keretek\n");
    uint8_t d[8], len;
    mp_input_edge_t a = {.input = 6, .state = 1, .time = 0xBEEF, .all = 0x41, .seq = 200}, b;
    mp_input_encode_edge(&a, d, &len);
    CHECK(len == 6 && mp_input_decode_edge(d, len, &b) && b.input == 6 && b.state == 1 && b.time == 0xBEEF &&
          b.all == 0x41 && b.seq == 200);
    d[0] = 7;
    CHECK(!mp_input_decode_edge(d, len, &b));
    mp_input_meas_t m = {.kind = MP_IN_TPDO2_ENV, .temp = -1234, .rh = 4567}, m2;
    mp_input_encode_meas(&m, d, &len);
    CHECK(len == 5 && mp_input_decode_meas(d, len, &m2) && m2.temp == -1234 && m2.rh == 4567);
    m = (mp_input_meas_t){.kind = MP_IN_TPDO2_ANALOG, .input = 3, .mv = 3300};
    mp_input_encode_meas(&m, d, &len);
    CHECK(len == 4 && mp_input_decode_meas(d, len, &m2) && m2.input == 3 && m2.mv == 3300);
}

static void test_debounce(void)
{
    printf("Pergésmentesítés, élek időbélyeggel\n");
    input_init(&e);
    sample(0x00, 10);
    input_event_t ev;
    CHECK(!input_pop(&e, &ev)); /* induláskor nincs él */

    /* pergő nyomás: 5 ms-onként vált 20 ms-ig, aztán stabil */
    for (int i = 0; i < 4; i++) {
        sample(0x01, 5);
        sample(0x00, 5);
    }
    CHECK(!input_pop(&e, &ev));
    uint32_t t0 = e.now_ms;
    sample(0x01, IN_DEFAULT_DEBOUNCE_MS + 1);
    CHECK(input_pop(&e, &ev) && !ev.is_analog && ev.input == 0 && ev.state == 1);
    CHECK(ev.time_ms == t0 + 1 || ev.time_ms == t0); /* az első stabil pillanat, nem a debounce vége */
    CHECK(!input_pop(&e, &ev));
    sample(0x00, 40);
    CHECK(input_pop(&e, &ev) && ev.state == 0 && e.edges[0] == 2);

    /* külön debounce bemenetenként; invertálás */
    e.debounce_ms[2] = 200;
    sample(0x04, 100);
    CHECK(!input_pop(&e, &ev));
    sample(0x04, 101);
    CHECK(input_pop(&e, &ev) && ev.input == 2 && ev.state == 1);
    input_set_invert(&e, 0x04); /* Hall: LOW = zárva → most a 0x04 szint = 0 */
    CHECK(!(e.stable & 0x04));
    CHECK(!input_pop(&e, &ev)); /* az invertálás nem él */

    /* kikapcsolt és analóg bemenet nem ad élt */
    e.mode[1] = MP_IN_MODE_OFF;
    sample(0x06, 100);
    CHECK(!input_pop(&e, &ev));
    e.mode[4] = MP_IN_MODE_ANALOG;
    e.analog_delta[4] = 100;
    input_analog(&e, 4, 1000);
    CHECK(input_pop(&e, &ev) && ev.is_analog && ev.mv == 1000);
    input_analog(&e, 4, 1050);
    CHECK(!input_pop(&e, &ev));
    input_analog(&e, 4, 900);
    CHECK(input_pop(&e, &ev) && ev.mv == 900);
    CHECK(e.analog_mv[4] == 900);
}

/* ---- az alkalmazás a vezérlővel ---- */

static struct {
    mp_frame_t q[256];
    int from[256];
    int head, tail;
    uint32_t now;
} bus;
static input_app_t ia;
static mp_master_t m;
static uint8_t raw;
static mp_input_edge_t edges[32];
static int nedges, nenv, sdo_done;
static mp_input_meas_t env;
static uint8_t sdo_err;

static bool push(int from, const mp_frame_t *f)
{
    int nx = (bus.tail + 1) % 256;
    if (nx == bus.head) return false;
    bus.q[bus.tail] = *f;
    bus.from[bus.tail] = from;
    bus.tail = nx;
    return true;
}
static bool ia_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(0, f); }
static bool m_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(-1, f); }
static void m_pdo(void *ctx, const mp_module_t *mod, uint8_t func, const uint8_t *d, uint8_t len)
{
    (void)ctx; (void)mod;
    if (func == MP_FUNC_TPDO1 && nedges < 32 && mp_input_decode_edge(d, len, &edges[nedges])) nedges++;
    if (func == MP_FUNC_TPDO2 && mp_input_decode_meas(d, len, &env) && env.kind == MP_IN_TPDO2_ENV) nenv++;
}
static void m_sdo(void *ctx, const mp_module_t *mod, uint8_t op, uint16_t a, uint32_t v, uint8_t err)
{
    (void)ctx; (void)mod; (void)op; (void)a; (void)v;
    sdo_done++;
    sdo_err = err;
}

static void run(uint32_t n)
{
    while (n--) {
        bus.now++;
        mp_master_tick(&m, bus.now);
        input_app_tick(&ia, bus.now, raw);
        while (bus.head != bus.tail) {
            mp_frame_t f = bus.q[bus.head];
            int from = bus.from[bus.head];
            bus.head = (bus.head + 1) % 256;
            if (from == -1) input_app_rx(&ia, &f, bus.now);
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
    printf("Bemeneti modul a vezérlővel: beállítás előtt csend, utána élek sorszámmal\n");
    memset(&bus, 0, sizeof(bus));
    ia.hw = (input_app_hw_t){.can_send = ia_send};
    uint8_t uid[12] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0, 1, 2};
    input_app_init(&ia, uid, 1, bus.now);
    memset(&m, 0, sizeof(m));
    m.send = m_send;
    m.on_pdo = m_pdo;
    m.on_sdo = m_sdo;
    mp_master_init(&m, bus.now);
    run(2000);
    uint8_t n = ia.node.node_id;
    CHECK(n != 0 && m.modules[0].hw_type == MP_HW_TYPE_INPUT);

    raw = 0x01;
    run(100);
    CHECK(nedges == 0); /* nincs beállítva */

    CHECK(wr(n, MP_REG_IN_INVERT, 0x02) == 0);
    CHECK(wr(n, MP_REG_IN_DEBOUNCE + 3, 0) == MP_SDO_E_VALUE);
    CHECK(wr(n, MP_REG_IN_MODE + 6, 3) == MP_SDO_E_VALUE);
    CHECK(wr(n, MP_REG_IN_CONFIGURED, 1) == 0);
    raw = 0x00;
    run(50);
    raw = 0x01;
    run(50);
    CHECK(nedges == 2 && edges[0].state == 0 && edges[1].state == 1 && edges[1].seq == edges[0].seq + 1);
    uint16_t dt = (uint16_t)(edges[1].time - edges[0].time);
    CHECK(dt >= 49 && dt <= 51); /* a modul időbélyege a valódi időközt adja */
    CHECK(edges[1].all == (0x01 | 0x02)); /* IN1 invertálva: alapból „aktív” */

    /* gyors sorozat: semmi sem vész el */
    for (int i = 0; i < 6; i++) {
        raw ^= 0x08;
        run(40);
    }
    CHECK(nedges == 8);

    /* környezeti mérés */
    input_app_set_env(&ia, 2150, 4800);
    CHECK(wr(n, MP_REG_ENV_PERIOD, 10) == 0);
    run(25000);
    CHECK(nenv >= 2 && nenv <= 4 && env.temp == 2150 && env.rh == 4800);
}

int main(void)
{
    test_frames();
    test_debounce();
    test_app();
    return test_summary();
}
