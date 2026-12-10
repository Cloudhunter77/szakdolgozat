/*
 * Vezérlő-mag – tesztek Linuxon (make test).
 * A végén a teljes lánc: Matter-lámpa állapota → vz_bridge → szimulált CAN → virtuális LED-modul (led_app) →
 * LED-motor csatornaértékei.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "input_app.h"
#include "led_app.h"
#include "relay_app.h"
#include "mp_regs.h"
#include "test.h"
#include "vz_bridge.h"
#include "vz_color.h"
#include "vz_config.h"

/* ---------------- keverés ---------------- */

static float light_of(uint16_t v) { return mp_led_p_to_light((float)v / 65535.0f); }

static void test_mix(void)
{
    printf("Színkeverés\n");
    uint16_t o[3];
    vz_group_t mono = {.type = VZ_LIGHT_MONO, .first = 3};
    vz_light_state_t s = {.on = true, .level = 254};
    CHECK(vz_mix(&mono, &s, o) == 1 && o[0] == 65535);
    s.level = 127;
    vz_mix(&mono, &s, o);
    CHECK(abs((int)o[0] - 32768) < 200); /* a Matter-fényerő az érzeti skálán egyenletes */
    s.level = 1;
    vz_mix(&mono, &s, o);
    CHECK(o[0] > 9 && o[0] < 400); /* a legkisebb fényerő a dither villogás-határa fölött */
    s.on = false;
    vz_mix(&mono, &s, o);
    CHECK(o[0] == 0);

    /* CCT 3000/6000 K, max. fényerős keverés (D16) */
    vz_group_t cct = {.type = VZ_LIGHT_CCT, .first = 0, .kelvin_warm = 3000, .kelvin_cold = 6000};
    s = (vz_light_state_t){.on = true, .level = 254, .mode = VZ_COLOR_CT, .mireds = 333};
    CHECK(vz_mix(&cct, &s, o) == 2 && o[0] == 65535 && o[1] == 0);
    s.mireds = 167;
    vz_mix(&cct, &s, o);
    CHECK(o[0] == 0 && o[1] == 65535);
    s.mireds = 250; /* a mired-skála közepe: mindkettő teljes */
    vz_mix(&cct, &s, o);
    CHECK(o[0] == 65535 && abs((int)o[1] - 65535) < 300);
    s.mireds = 500; /* a tartományon kívül: a meleg végre szorítva */
    vz_mix(&cct, &s, o);
    CHECK(o[0] == 65535 && o[1] == 0);
    /* állandó összfény: középen fele-fele fény */
    cct.cct_constant = true;
    s.mireds = 250;
    vz_mix(&cct, &s, o);
    CHECK(fabsf(light_of(o[0]) - 0.5f) < 0.01f && fabsf(light_of(o[1]) - 0.5f) < 0.01f);

    /* RGB */
    vz_group_t rgb = {.type = VZ_LIGHT_RGB, .first = 2};
    s = (vz_light_state_t){.on = true, .level = 254, .mode = VZ_COLOR_HS, .hue = 0, .sat = 254};
    CHECK(vz_mix(&rgb, &s, o) == 3 && o[0] == 65535 && o[1] == 0 && o[2] == 0);
    s.hue = 65536u / 3u; /* 120° = zöld */
    vz_mix(&rgb, &s, o);
    CHECK(o[0] < 50 && o[1] == 65535 && o[2] < 50);
    s.sat = 0; /* fehér */
    vz_mix(&rgb, &s, o);
    CHECK(o[0] == 65535 && o[1] == 65535 && o[2] == 65535);
    /* XY: D65 fehérpont → kb. egyforma */
    s.mode = VZ_COLOR_XY;
    s.x = (uint16_t)(0.3127f * 65536.0f);
    s.y = (uint16_t)(0.3290f * 65536.0f);
    vz_mix(&rgb, &s, o);
    CHECK(light_of(o[0]) > 0.95f && light_of(o[1]) > 0.95f && light_of(o[2]) > 0.95f);
    /* CT RGB-szalagon: 2700 K melegebb (több piros, kevesebb kék), mint 6500 K */
    s.mode = VZ_COLOR_CT;
    s.mireds = 370;
    vz_mix(&rgb, &s, o);
    float warm_b = light_of(o[2]);
    CHECK(o[0] == 65535 && warm_b < 0.5f);
    s.mireds = 154;
    vz_mix(&rgb, &s, o);
    CHECK(light_of(o[2]) > 0.9f);

    float x, y;
    vz_ct_to_xy(6504.0f, &x, &y);
    CHECK(fabsf(x - 0.3135f) < 0.003f && fabsf(y - 0.3237f) < 0.003f); /* a Planck-görbén, a D65 közelében */
}

/* ---------------- beállítás-szöveg ---------------- */

static void test_config(void)
{
    printf("Beállítás szövegként (D128)\n");
    vz_led_cfg_t c;
    char err[96], buf[200];
    CHECK(vz_led_cfg_parse("rgb:1-3 mono:4 cct:5-6@3000/6000 limit:9000 trip:16000 max:4000 max:4=2500 fuse:3=4000 dead:120",
                           &c, err, sizeof(err)) == 0);
    CHECK(c.ngroups == 3);
    CHECK(c.groups[0].type == VZ_LIGHT_RGB && c.groups[0].first == 0);
    CHECK(c.groups[1].type == VZ_LIGHT_MONO && c.groups[1].first == 3);
    CHECK(c.groups[2].type == VZ_LIGHT_CCT && c.groups[2].first == 4 && c.groups[2].kelvin_warm == 3000 &&
          c.groups[2].kelvin_cold == 6000 && !c.groups[2].cct_constant);
    CHECK(c.current_limit_ma == 9000 && c.trip_ma == 16000);
    CHECK(c.ch_max_ma[0] == 4000 && c.ch_max_ma[3] == 2500 && c.ch_max_ma[5] == 4000);
    CHECK(c.block_fuse_ma[0] == 0 && c.block_fuse_ma[2] == 4000);
    CHECK(c.deadtime[5] == 120);

    /* oda-vissza */
    CHECK(vz_led_cfg_format(&c, buf, sizeof(buf)) > 0);
    vz_led_cfg_t c2;
    CHECK(vz_led_cfg_parse(buf, &c2, err, sizeof(err)) == 0 && memcmp(&c, &c2, sizeof(c)) == 0);
    printf("  kanonikus alak: %s\n", buf);

    /* alapértelmezett színhőmérséklet, cctc */
    CHECK(vz_led_cfg_parse("cctc:3-4", &c, err, sizeof(err)) == 0 && c.groups[0].kelvin_warm == 2700 &&
          c.groups[0].cct_constant);

    /* hibák – magyar hibaüzenettel */
    const char *bad[] = {"rgb:5-7", "rgb:1-2", "cct:2-3", "mono:7", "mono:0", "rgb:1-3 mono:2", "cct:1-2@6000/3000",
                         "limit:20000", "max:7=100", "fuse:4=1000", "foo:1", "mono", "mono:1x", "dead:900"};
    int nbad = 0;
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        if (vz_led_cfg_parse(bad[i], &c, err, sizeof(err)) == 0) {
            nbad++;
            printf("  elfogadta, pedig hibás: %s\n", bad[i]);
        } else if (!err[0]) {
            nbad++;
        }
    }
    CHECK(nbad == 0);
    vz_led_cfg_parse("cct:2-3", &c, err, sizeof(err));
    printf("  példa hibaüzenet: %s\n", err);
    CHECK(vz_led_cfg_format(&c2, buf, 10) == -1); /* nem fér el */

    vz_cfg_t g, g2;
    CHECK(vz_cfg_parse(MP_HW_TYPE_RELAY_24V, "pair:1-2 max:1=35000 max:2=35000 dead:800", &g, err, sizeof(err)) == 0);
    CHECK(g.u.relay.interlock == 1 && g.u.relay.max_on_ms[1] == 35000 && g.u.relay.max_on_ms[2] == 0 &&
          g.u.relay.deadtime_ms == 800);
    CHECK(vz_cfg_format(&g, buf, sizeof(buf)) > 0 && vz_cfg_parse(g.hw_type, buf, &g2, err, sizeof(err)) == 0 &&
          memcmp(&g, &g2, sizeof(g)) == 0);
    printf("  relé: %s\n", buf);
    CHECK(vz_cfg_parse(MP_HW_TYPE_INPUT, "btn:0 door:1 pir:2 switch:3 analog:4@100 inv:1 deb:1=50 env:60", &g, err,
                       sizeof(err)) == 0);
    CHECK(g.u.input.type[0] == VZ_IN_BUTTON && g.u.input.type[1] == VZ_IN_CONTACT && g.u.input.type[4] == VZ_IN_ANALOG &&
          g.u.input.analog_delta[4] == 100 && g.u.input.invert == 0x02 && g.u.input.debounce_ms[1] == 50 &&
          g.u.input.type[5] == VZ_IN_OFF && g.u.input.env_set && g.u.input.env_period_s == 60);
    CHECK(vz_cfg_format(&g, buf, sizeof(buf)) > 0 && vz_cfg_parse(g.hw_type, buf, &g2, err, sizeof(err)) == 0 &&
          memcmp(&g, &g2, sizeof(g)) == 0);
    printf("  bemenet: %s\n", buf);
    const char *bad2[] = {"pair:2-3", "max:5=10", "dead:10"};
    for (size_t i = 0; i < 3; i++) CHECK(vz_cfg_parse(MP_HW_TYPE_RELAY_24V, bad2[i], &g, err, sizeof(err)) != 0);
    const char *bad3[] = {"btn:7", "btn:0 door:0", "inv:9", "deb:0", "env:5000", "analog:1@x"};
    for (size_t i = 0; i < 6; i++) CHECK(vz_cfg_parse(MP_HW_TYPE_INPUT, bad3[i], &g, err, sizeof(err)) != 0);
    CHECK(vz_cfg_parse(99, "", &g, err, sizeof(err)) != 0);
}

/* ---------------- a teljes lánc ---------------- */

/* 0, 1: LED-modul, 2: relémodul, 3: bemeneti modul */
#define N_MOD 4
#define QLEN 512

static struct {
    mp_frame_t f[QLEN];
    int from[QLEN];
    int head, tail;
    uint32_t now;
} bus;

typedef struct {
    int kind; /* 0 LED, 1 relé, 2 bemenet */
    led_app_t led;
    relay_app_t relay;
    input_app_t input;
    uint8_t raw; /* a bemeneti modul nyers bemenetei */
    uint8_t relay_out;
    bool plugged;
    int idx;
} vmod_t;

static vmod_t vm[N_MOD];
static vz_bridge_t br;

static struct {
    uint32_t uid[8];
    uint8_t node[8];
    int n;
    char cfg_text[8][VZ_CFG_TEXT_MAX];
    uint32_t cfg_uid[8];
    int ncfg;
    int configured, booted, offline, emcy, local;
    uint16_t emcy_code;
    int gest[7];
    uint8_t last_gest_count;
    mp_relay_status_t relay_st;
} nvs;

static bool push(int from, const mp_frame_t *f)
{
    int next = (bus.tail + 1) % QLEN;
    if (next == bus.head) return false;
    bus.f[bus.tail] = *f;
    bus.from[bus.tail] = from;
    bus.tail = next;
    return true;
}
static bool vm_send(void *ctx, const mp_frame_t *f)
{
    vmod_t *v = ctx;
    return v->plugged ? push(v->idx, f) : true;
}
static void vm_relay_out(void *ctx, uint8_t mask) { ((vmod_t *)ctx)->relay_out = mask; }
static bool br_send(void *ctx, const mp_frame_t *f) { (void)ctx; return push(-1, f); }

static void vm_tick(vmod_t *v)
{
    if (v->kind == 0) led_app_tick(&v->led, bus.now);
    else if (v->kind == 1) relay_app_tick(&v->relay, bus.now);
    else input_app_tick(&v->input, bus.now, v->raw);
}
static void vm_rx(vmod_t *v, const mp_frame_t *f)
{
    if (v->kind == 0) led_app_rx(&v->led, f, bus.now);
    else if (v->kind == 1) relay_app_rx(&v->relay, f, bus.now);
    else input_app_rx(&v->input, f, bus.now);
}
static mp_node_t *vm_node(vmod_t *v)
{
    return v->kind == 0 ? &v->led.node : v->kind == 1 ? &v->relay.node : &v->input.node;
}

static void run(uint32_t ms)
{
    while (ms--) {
        bus.now++;
        vz_tick(&br, bus.now);
        for (int i = 0; i < N_MOD; i++) {
            if (vm[i].plugged) vm_tick(&vm[i]);
        }
        while (bus.head != bus.tail) {
            mp_frame_t f = bus.f[bus.head];
            int from = bus.from[bus.head];
            bus.head = (bus.head + 1) % QLEN;
            if (from != -1) vz_rx(&br, &f, bus.now);
            for (int i = 0; i < N_MOD; i++) {
                if (i != from && vm[i].plugged) vm_rx(&vm[i], &f);
            }
        }
    }
}

static uint8_t n_lookup(void *ctx, uint32_t uid)
{
    (void)ctx;
    for (int i = 0; i < nvs.n; i++) if (nvs.uid[i] == uid) return nvs.node[i];
    return 0;
}
static void n_store(void *ctx, uint32_t uid, uint8_t node)
{
    (void)ctx;
    nvs.uid[nvs.n] = uid;
    nvs.node[nvs.n++] = node;
}
static bool n_used(void *ctx, uint8_t node)
{
    (void)ctx;
    for (int i = 0; i < nvs.n; i++) if (nvs.node[i] == node) return true;
    return false;
}
static bool c_load(void *ctx, uint32_t uid, char *buf, size_t len)
{
    (void)ctx;
    for (int i = 0; i < nvs.ncfg; i++) {
        if (nvs.cfg_uid[i] == uid) {
            snprintf(buf, len, "%s", nvs.cfg_text[i]);
            return true;
        }
    }
    return false;
}
static void c_store(void *ctx, uint32_t uid, const char *text)
{
    (void)ctx;
    int i = 0;
    while (i < nvs.ncfg && nvs.cfg_uid[i] != uid) i++;
    if (i == nvs.ncfg) nvs.ncfg++;
    nvs.cfg_uid[i] = uid;
    snprintf(nvs.cfg_text[i], sizeof(nvs.cfg_text[i]), "%s", text);
}
static void on_module(void *ctx, const mp_module_t *m, mp_event_t ev)
{
    (void)ctx; (void)m;
    if (ev == MP_EV_BOOTED) nvs.booted++;
    if (ev == MP_EV_OFFLINE) nvs.offline++;
}
static void on_configured(void *ctx, const mp_module_t *m, const vz_cfg_t *cfg)
{
    (void)ctx; (void)m; (void)cfg;
    nvs.configured++;
}
static void on_emcy(void *ctx, const mp_module_t *m, uint16_t code, uint32_t fl)
{
    (void)ctx; (void)m; (void)fl;
    nvs.emcy++;
    nvs.emcy_code = code;
}
static void on_gest(void *ctx, const mp_module_t *m, uint8_t input, vz_gesture_t g, uint8_t count)
{
    (void)ctx; (void)m; (void)input;
    nvs.gest[g]++;
    nvs.last_gest_count = count;
}
static void on_local(void *ctx, const mp_module_t *m, uint8_t idx, bool on)
{
    (void)ctx; (void)m; (void)idx; (void)on;
    nvs.local++;
}
static void on_relay(void *ctx, const mp_module_t *m, const mp_relay_status_t *st)
{
    (void)ctx; (void)m;
    nvs.relay_st = *st;
}

static const char *const cfg_of[N_MOD] = {
    "cct:1-2@3000/6000 rgb:3-5 mono:6 limit:9000 max:3000",
    "mono:1 mono:2 limit:5000",
    "pair:1-2 max:1=35000 max:2=35000",
    "btn:0 btn:1 door:2",
};

static void world(bool with_cfg)
{
    memset(&bus, 0, sizeof(bus));
    memset(&nvs, 0, sizeof(nvs));
    for (int i = 0; i < N_MOD; i++) {
        vmod_t *v = &vm[i];
        memset(v, 0, sizeof(*v));
        v->idx = i;
        v->plugged = true;
        v->kind = i < 2 ? 0 : i == 2 ? 1 : 2;
        v->raw = 0x7F; /* a bemenetek felhúzva (nyitott érintkező) */
        uint8_t uid[12];
        for (int k = 0; k < 12; k++) uid[k] = (uint8_t)(0x90 + i * 13 + k);
        if (v->kind == 0) {
            v->led.hw = (led_app_hw_t){.ctx = v, .can_send = vm_send};
            led_app_init(&v->led, uid, 1, 3200, bus.now);
        } else if (v->kind == 1) {
            v->relay.hw = (relay_app_hw_t){.ctx = v, .can_send = vm_send, .set_outputs = vm_relay_out};
            relay_app_init(&v->relay, uid, MP_HW_TYPE_RELAY_24V, 1, bus.now);
        } else {
            v->input.hw = (input_app_hw_t){.ctx = v, .can_send = vm_send};
            input_app_init(&v->input, uid, 1, bus.now);
        }
        if (with_cfg) {
            nvs.cfg_uid[nvs.ncfg] = vm_node(v)->uid32;
            snprintf(nvs.cfg_text[nvs.ncfg++], VZ_CFG_TEXT_MAX, "%s", cfg_of[i]);
        }
    }
    memset(&br, 0, sizeof(br));
    br.hw = (vz_hw_t){.can_send = br_send, .nvs_node_lookup = n_lookup, .nvs_node_store = n_store,
                      .nvs_node_used = n_used, .cfg_load = c_load, .cfg_store = c_store, .on_module = on_module,
                      .on_configured = on_configured, .on_emcy = on_emcy, .on_gesture = on_gest,
                      .on_local = on_local, .on_relay_status = on_relay};
    vz_init(&br, bus.now);
}

static void test_end_to_end(void)
{
    printf("Teljes lánc: Matter-állapot → híd → CAN → LED-modul\n");
    world(true);
    run(2000);
    CHECK(nvs.booted == N_MOD && nvs.configured == N_MOD);
    led_app_t *a0 = &vm[0].led;
    uint8_t n0 = a0->node.node_id, n1 = vm[1].led.node.node_id;
    CHECK(a0->eng.cfg.configured && a0->eng.cfg.current_limit_ma == 9000 && a0->eng.cfg.ch_max_ma[5] == 3000);
    CHECK(vm[1].led.eng.cfg.current_limit_ma == 5000);

    vz_light_state_t cct = {.on = true, .level = 254, .mode = VZ_COLOR_CT, .mireds = 250};
    CHECK(vz_light_set(&br, n0, 0, &cct, 5));
    run(600);
    uint16_t exp[3];
    vz_mix(&vz_mod(&br, n0)->cfg.u.led.groups[0], &cct, exp);
    CHECK(led_level(&a0->eng, 0) == exp[0] && led_level(&a0->eng, 1) == exp[1]);
    CHECK(a0->eng.k == 1.0f);

    vz_light_state_t red = {.on = true, .level = 127, .mode = VZ_COLOR_HS, .hue = 0, .sat = 254};
    CHECK(vz_light_set(&br, n0, 1, &red, 0));
    run(5);
    CHECK(led_level(&a0->eng, 2) > 30000 && led_level(&a0->eng, 3) == 0 && led_level(&a0->eng, 4) == 0);
    CHECK(!vz_light_set(&br, n0, 3, &red, 0));

    vz_light_state_t wake = {.on = true, .level = 254};
    CHECK(vz_light_set(&br, n0, 2, &wake, 18000));
    run(20);
    CHECK(a0->eng.cfg.long_transition_ms == 1800000u && a0->eng.t_total[5] == 1800000u);
    run(1000);
    CHECK(led_level(&a0->eng, 5) > 0 && led_level(&a0->eng, 5) < 100);

    vz_light_state_t on = {.on = true, .level = 200};
    CHECK(vz_light_set(&br, n1, 1, &on, 0));
    run(5);
    CHECK(led_level(&vm[1].led.eng, 1) > 0 && led_level(&vm[1].led.eng, 0) == 0);

    /* a modul újraindul: a vezérlő leküldi a beállítást és az állapotot (D22) */
    uint16_t before0 = led_level(&a0->eng, 0), before2 = led_level(&a0->eng, 2);
    uint8_t uid[12];
    memcpy(uid, a0->node.uid, 12);
    led_app_init(a0, uid, 1, 3200, bus.now);
    CHECK(led_level(&a0->eng, 0) == 0);
    run(2000);
    CHECK(nvs.configured == N_MOD + 1);
    CHECK(led_level(&a0->eng, 0) == before0 && led_level(&a0->eng, 2) == before2);
    CHECK(a0->node.node_id == n0);

    led_app_on_break(a0);
    run(5);
    CHECK(nvs.emcy >= 1 && nvs.emcy_code == MP_EMCY_OVERCURRENT);
    CHECK(vz_light_set(&br, n0, 0, &cct, 0));
    run(5);
    CHECK(led_level(&a0->eng, 0) == exp[0] && !a0->eng.tripped);
}

/* a gomb GND-re zár (a modulon felhúzás): lenyomva LOW */
static void press(vmod_t *in, uint8_t bit, uint32_t hold_ms)
{
    in->raw &= (uint8_t)~bit;
    run(hold_ms);
    in->raw |= bit;
    run(60);
}

static void test_relay_and_input(void)
{
    printf("Relé és bemenet: beállítás, gesztusok, reteszelés a vezérlőn át\n");
    world(true);
    run(2000);
    vmod_t *rm = &vm[2], *im = &vm[3];
    uint8_t nr = rm->relay.node.node_id;
    CHECK(rm->relay.eng.configured && rm->relay.eng.interlock == 1 && rm->relay.eng.max_on_ms[0] == 35000);
    CHECK(im->input.configured && im->input.eng.mode[3] == MP_IN_MODE_OFF && im->input.eng.invert == 0x07);
    /* inv:N az alapértelmezést fordítja meg: a pir alapból nem invertált, a gomb igen */
    {
        vz_cfg_t g;
        char e2[96];
        CHECK(vz_cfg_parse(MP_HW_TYPE_INPUT, "btn:0 pir:1 door:2 switch:3 inv:0 inv:1", &g, e2, sizeof(e2)) == 0);
        CHECK(vz_input_invert_mask(&g.u.input) == 0x0E);
    }

    /* relé a Matter-oldalról; reteszelt pár irányváltása */
    CHECK(vz_relay_set(&br, nr, 0, true, 0));
    run(5);
    CHECK(rm->relay_out == 0x01);
    CHECK(vz_relay_set(&br, nr, 1, true, 0));
    run(5);
    CHECK(rm->relay_out == 0x00); /* holtidő */
    run(600);
    CHECK(rm->relay_out == 0x02);
    /* a vezérlő kért állapota az modulét követi (a K1-et a modul vette le) */
    CHECK(vz_mod(&br, nr)->relay_req == 0x02);

    /* impulzus: 1 s, aztán magától KI, a vezérlő is KI-nek látja */
    CHECK(vz_relay_set(&br, nr, 3, true, 10));
    run(5);
    CHECK(rm->relay_out & 0x08);
    run(1100);
    CHECK(!(rm->relay_out & 0x08) && !(vz_mod(&br, nr)->relay_req & 0x08));

    /* gombnyomások: rövid, dupla, hosszú */
    press(im, 0x01, 100);
    run(400);
    CHECK(nvs.gest[VZ_G_PRESS] == 1 && nvs.gest[VZ_G_SHORT_RELEASE] == 1 && nvs.gest[VZ_G_MULTI_COMPLETE] == 1 &&
          nvs.last_gest_count == 1);
    press(im, 0x01, 100);
    run(100);
    press(im, 0x01, 100);
    run(400);
    CHECK(nvs.gest[VZ_G_MULTI_COMPLETE] == 2 && nvs.last_gest_count == 2);
    press(im, 0x01, 800);
    run(400);
    CHECK(nvs.gest[VZ_G_LONG_PRESS] == 1 && nvs.gest[VZ_G_LONG_RELEASE] == 1 && nvs.gest[VZ_G_MULTI_COMPLETE] == 2);
    /* ajtó (alapból invertált – Hall: mágnesnél LOW = csukva): nyers 1 = nyitva */
    im->raw &= (uint8_t)~0x04;
    run(60);
    CHECK(nvs.gest[VZ_G_ON] == 1);
    im->raw |= 0x04;
    run(60);
    CHECK(nvs.gest[VZ_G_OFF] == 1);
}

static void test_local_rules(void)
{
    printf("Helyi szabályok, ha a HA nem elérhető (D132)\n");
    world(true);
    run(2000);
    uint8_t ni = vm[3].input.node.node_id, nl = vm[1].led.node.node_id, nr = vm[2].relay.node.node_id;
    char rules[96], err[96];
    snprintf(rules, sizeof(rules), "%u.0:short=toggle:%u.1 %u.1:long=on:%u.3 %u.1:double=off:%u.3", ni, nl, ni, nr,
             ni, nr);
    CHECK(vz_set_rules(&br, rules, err, sizeof(err)));
    CHECK(br.nrules == 3);
    CHECK(!vz_set_rules(&br, "1.9:short=toggle:2.1", err, sizeof(err)));
    printf("  példa hibaüzenet: %s\n", err);
    CHECK(br.nrules == 3); /* a hibás nem írta felül */

    /* a HA elérhető: a gomb csak esemény a Matter felé, a lámpa nem kapcsol */
    press(&vm[3], 0x01, 100);
    run(400);
    CHECK(led_level(&vm[1].led.eng, 0) == 0 && nvs.local == 0);

    /* a HA kiesik: a vezérlő maga kapcsol */
    vz_set_ha_online(&br, false);
    press(&vm[3], 0x01, 100);
    run(1000);
    CHECK(led_level(&vm[1].led.eng, 0) > 60000 && nvs.local == 1);
    press(&vm[3], 0x01, 100);
    run(1000);
    CHECK(led_level(&vm[1].led.eng, 0) == 0 && nvs.local == 2);
    /* hosszú nyomás → a K3 relé BE, dupla → KI */
    press(&vm[3], 0x02, 800);
    run(20);
    CHECK(vm[2].relay_out & 0x04);
    press(&vm[3], 0x02, 100);
    run(100);
    press(&vm[3], 0x02, 100);
    run(400);
    CHECK(!(vm[2].relay_out & 0x04));
}

static void test_runtime_config(void)
{
    printf("Beállítás nélküli modul, majd beállítás futás közben\n");
    world(false);
    run(2000);
    CHECK(nvs.booted == N_MOD && nvs.configured == 0);
    led_app_t *a1 = &vm[1].led;
    CHECK(!a1->eng.cfg.configured);
    uint8_t n1 = a1->node.node_id;
    vz_light_state_t on = {.on = true, .level = 254};
    CHECK(!vz_light_set(&br, n1, 0, &on, 0));

    char err[96];
    CHECK(!vz_set_config(&br, n1, "rgb:4-6 cct:2-3", err, sizeof(err)));
    CHECK(vz_set_config(&br, n1, "rgb:4-6 cct:1-2", err, sizeof(err)));
    run(200);
    CHECK(nvs.configured == 1 && a1->eng.cfg.configured);
    CHECK(nvs.ncfg == 1 && strstr(nvs.cfg_text[0], "rgb:4-6") != NULL);
    vz_light_state_t blue = {.on = true, .level = 254, .mode = VZ_COLOR_HS, .hue = 43690, .sat = 254};
    CHECK(vz_light_set(&br, n1, 0, &blue, 0));
    run(5);
    CHECK(led_level(&a1->eng, 5) == 65535 && led_level(&a1->eng, 3) < 50);

    /* relé beállítása szövegből; rossz kulcs a relén */
    uint8_t nr = vm[2].relay.node.node_id;
    CHECK(!vz_set_config(&br, nr, "rgb:1-3", err, sizeof(err)));
    CHECK(vz_set_config(&br, nr, "pair:3-4 dead:800", err, sizeof(err)));
    run(200);
    CHECK(vm[2].relay.eng.interlock == 2 && vm[2].relay.eng.deadtime_ms == 800);

    /* a vezérlő újraindul: az NVS-ből ugyanaz a cím és a beállítás */
    vz_init(&br, bus.now);
    run(2000);
    CHECK(nvs.configured == 4 && vz_mod(&br, n1) && vz_mod(&br, n1)->cfg.u.led.ngroups == 2);

    /* újraküldés változatlan csoportokkal (12-10): a lámpa ég tovább; a korlát nélküli beállítás az alapértékre áll;
     * a megadott CH_MAX törlése 0-t ír (önteszt), a meg nem adottat nem írja felül (az önteszt eredménye marad) */
    CHECK(vz_set_config(&br, n1, "rgb:4-6 cct:1-2 limit:1000 trip:9000 max:6=700", err, sizeof(err)));
    run(200);
    CHECK(a1->eng.cfg.current_limit_ma == 1000 && a1->trip_ma == 9000 && a1->eng.cfg.ch_max_ma[5] == 700);
    CHECK(led_level(&a1->eng, 5) == 65535);
    a1->eng.cfg.ch_max_ma[0] = 1234; /* mintha az önteszt mérte volna */
    CHECK(vz_set_config(&br, n1, "rgb:4-6 cct:1-2", err, sizeof(err)));
    run(200);
    CHECK(led_level(&a1->eng, 5) == 65535);
    CHECK(a1->eng.cfg.current_limit_ma == 15000 && a1->trip_ma == 18000);
    CHECK(a1->eng.cfg.ch_max_ma[5] == 0 && a1->eng.cfg.ch_max_ma[0] == 1234);
    /* más csoportokkal a régi lámpák kialszanak */
    CHECK(vz_set_config(&br, n1, "mono:6 cct:1-2", err, sizeof(err)));
    run(200);
    CHECK(led_level(&a1->eng, 5) == 0);
}

int main(void)
{
    test_mix();
    test_config();
    test_end_to_end();
    test_relay_and_input();
    test_local_rules();
    test_runtime_config();
    return test_summary();
}
