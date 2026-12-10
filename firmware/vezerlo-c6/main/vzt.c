/* Vezérlő – a modulbusz feladata (lásd vzt.h) */
#include "vzt.h"

#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_mac.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "led_app.h"
#include "nvs.h"
#include "vh.h"

static const char *TAG = "vzt";

#define VZT_TICK_MS 10 /* CONFIG_FREERTOS_HZ=100 → 1 tick = 10 ms */
#define VZT_QLEN 32
#define SIMQ_LEN 32

typedef enum { Q_LIGHT, Q_RELAY, Q_CALL, Q_HA } qkind_t;

typedef struct {
    uint8_t kind;
    uint8_t index;
    bool on;
    uint16_t transition_ds;
    uint32_t uid32;
    vz_light_state_t light;
    vzt_fn_t fn;
    void *arg;
    SemaphoreHandle_t done;
} qmsg_t;

static vz_bridge_t s_b;
static QueueHandle_t s_q;
static bool s_can_ok;
static uint32_t s_can_dropped, s_next_recover_ms;

/* ---- idő ---- */
static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* ---- NVS ---- */
#define NS_NODE "vz_node" /* "u<uid32 hex>" → node-ID */
#define NS_CFG "vz_cfg"   /* "u<uid32 hex>" → beállítás szövegként */

static void key_of(uint32_t uid32, char k[12]) { snprintf(k, 12, "u%08lx", (unsigned long)uid32); }

static uint8_t nvs_node_lookup(void *ctx, uint32_t uid32)
{
    (void)ctx;
    nvs_handle_t h;
    uint8_t n = 0;
    char k[12];
    key_of(uid32, k);
    if (nvs_open(NS_NODE, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, k, &n);
        nvs_close(h);
    }
    return n;
}

static void nvs_node_store(void *ctx, uint32_t uid32, uint8_t node)
{
    (void)ctx;
    nvs_handle_t h;
    char k[12];
    key_of(uid32, k);
    if (nvs_open(NS_NODE, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, k, node);
        nvs_commit(h);
        nvs_close(h);
    }
}

static bool nvs_node_used(void *ctx, uint8_t node)
{
    (void)ctx;
    nvs_iterator_t it = NULL;
    bool used = false;
    esp_err_t e = nvs_entry_find(NVS_DEFAULT_PART_NAME, NS_NODE, NVS_TYPE_U8, &it);
    while (e == ESP_OK && !used) {
        nvs_entry_info_t info;
        nvs_entry_info(it, &info);
        nvs_handle_t h;
        uint8_t n = 0;
        if (nvs_open(NS_NODE, NVS_READONLY, &h) == ESP_OK) {
            nvs_get_u8(h, info.key, &n);
            nvs_close(h);
        }
        used = n == node;
        e = nvs_entry_next(&it);
    }
    nvs_release_iterator(it);
    return used;
}

bool vzt_cfg_load(uint32_t uid32, char *buf, size_t len)
{
    nvs_handle_t h;
    char k[12];
    key_of(uid32, k);
    if (nvs_open(NS_CFG, NVS_READONLY, &h) != ESP_OK) return false;
    size_t l = len;
    esp_err_t e = nvs_get_str(h, k, buf, &l);
    nvs_close(h);
    return e == ESP_OK;
}

void vzt_cfg_store(uint32_t uid32, const char *text)
{
    nvs_handle_t h;
    char k[12];
    key_of(uid32, k);
    if (nvs_open(NS_CFG, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, k, text);
        nvs_commit(h);
        nvs_close(h);
    }
}

void vzt_cfg_erase(uint32_t uid32)
{
    nvs_handle_t h;
    char k[12];
    key_of(uid32, k);
    if (nvs_open(NS_CFG, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, k);
        nvs_commit(h);
        nvs_close(h);
    }
}

static bool cb_cfg_load(void *ctx, uint32_t uid32, char *buf, size_t len)
{
    (void)ctx;
    return vzt_cfg_load(uid32, buf, len);
}
static void cb_cfg_store(void *ctx, uint32_t uid32, const char *text)
{
    (void)ctx;
    vzt_cfg_store(uid32, text);
}

/* ---- virtuális modulok (a buszon „lógnak”, de csak a C6-on belül) ---- */

typedef struct {
    bool used;
    led_app_t app;
    uint32_t uid32;
    uint16_t last[LED_CH];
    uint32_t last_print_ms;
} sim_t;

static sim_t s_sim[VZT_MAX_SIM];
static mp_frame_t s_simq[SIMQ_LEN]; /* sim → vezérlő */
static unsigned s_simq_head, s_simq_tail;
static bool s_sim_verbose = true;

static bool sim_send(void *ctx, const mp_frame_t *f)
{
    (void)ctx;
    unsigned next = (s_simq_head + 1) % SIMQ_LEN;
    if (next == s_simq_tail) return false;
    s_simq[s_simq_head] = *f;
    s_simq_head = next;
    return true;
}

static void sim_noop_u16(void *ctx, uint16_t v)
{
    (void)ctx;
    (void)v;
}
static void sim_noop(void *ctx) { (void)ctx; }
static void sim_identify(void *ctx, uint8_t s)
{
    sim_t *m = ctx;
    printf("[sim %08lx] identify %u s\n", (unsigned long)m->uid32, s);
}

static void sim_uid(int i, uint8_t uid[12])
{
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_BASE);
    memset(uid, 0, 12);
    memcpy(uid, "SIM", 3);
    memcpy(uid + 4, mac, 6);
    uid[11] = (uint8_t)(0xA0 + i);
}

uint32_t vzt_sim_uid32(int i) { return (i >= 0 && i < VZT_MAX_SIM && s_sim[i].used) ? s_sim[i].uid32 : 0; }

#define NS_SIM "vz_sim"

int vzt_sim_add_led(vz_bridge_t *b, bool persist)
{
    (void)b;
    int i = 0;
    while (i < VZT_MAX_SIM && s_sim[i].used) i++;
    if (i == VZT_MAX_SIM) return -1;
    sim_t *m = &s_sim[i];
    memset(m, 0, sizeof *m);
    uint8_t uid[12];
    sim_uid(i, uid);
    led_app_init(&m->app, uid, 1, 3200, now_ms());
    m->app.hw = (led_app_hw_t){.ctx = m,
                               .can_send = sim_send,
                               .set_trip_ma = sim_noop_u16,
                               .rearm = sim_noop,
                               .identify = sim_identify,
                               .reset = sim_noop,
                               .enter_bootloader = sim_noop};
    m->uid32 = m->app.node.uid32;
    m->app.vbus_mv = 5100;
    m->used = true;
    /* alapbeállítás, ha még nincs: CCT az 1–2-n, RGB a 3–5-ön, egyszínű a 6-on */
    char text[VZ_CFG_TEXT_MAX];
    if (!vzt_cfg_load(m->uid32, text, sizeof text)) vzt_cfg_store(m->uid32, "cct:1-2@2700/6500 rgb:3-5 mono:6");
    if (persist) {
        nvs_handle_t h;
        if (nvs_open(NS_SIM, NVS_READWRITE, &h) == ESP_OK) {
            uint8_t n = 0;
            for (int k = 0; k < VZT_MAX_SIM; k++) n += s_sim[k].used;
            nvs_set_u8(h, "led", n);
            nvs_commit(h);
            nvs_close(h);
        }
    }
    printf("virtuális LED-modul #%d, UID32 %08lx – a buszon a címkiosztás után jelenik meg\n", i,
           (unsigned long)m->uid32);
    return i;
}

void vzt_sim_set_verbose(bool on) { s_sim_verbose = on; }

/* a virtuális modulok törlése: újraindítás után nem jönnek vissza (a hívó törli az endpointjaikat, és újraindít) */
void vzt_sim_clear_nvs(void)
{
    nvs_handle_t h;
    if (nvs_open(NS_SIM, NVS_READWRITE, &h) != ESP_OK) return;
    nvs_set_u8(h, "led", 0);
    nvs_commit(h);
    nvs_close(h);
}

static void sim_print_one(int i, sim_t *m)
{
    printf("[sim #%d node %u]", i, m->app.node.node_id);
    for (int c = 0; c < LED_CH; c++) printf(" CH%d %5.1f%%", c + 1, led_level(&m->app.eng, (uint8_t)c) * 100.0 / 65535.0);
    printf("\n");
}

void vzt_sim_print(void)
{
    for (int i = 0; i < VZT_MAX_SIM; i++)
        if (s_sim[i].used) sim_print_one(i, &s_sim[i]);
}

static void sim_tick(uint32_t t)
{
    for (int i = 0; i < VZT_MAX_SIM; i++) {
        sim_t *m = &s_sim[i];
        if (!m->used) continue;
        led_app_tick(&m->app, t);
        /* a kimenet változását kiírja (átmenet közben legfeljebb 2/s) */
        bool changed = false;
        for (int c = 0; c < LED_CH; c++) {
            uint16_t l = led_level(&m->app.eng, (uint8_t)c);
            if ((l > m->last[c] ? l - m->last[c] : m->last[c] - l) > 300) changed = true;
        }
        if (changed && s_sim_verbose && t - m->last_print_ms >= 500) {
            for (int c = 0; c < LED_CH; c++) m->last[c] = led_level(&m->app.eng, (uint8_t)c);
            m->last_print_ms = t;
            sim_print_one(i, m);
        }
    }
}

/* ---- a busz ---- */

static bool can_send(void *ctx, const mp_frame_t *f)
{
    (void)ctx;
    uint32_t t = now_ms();
    for (int i = 0; i < VZT_MAX_SIM; i++)
        if (s_sim[i].used) led_app_rx(&s_sim[i].app, f, t);
    if (!s_can_ok) return true; /* csak virtuális modulok */
    vh_can_status_t st;
    vh_can_get_status(&st);
    if (st.state == 3) { /* bus-off: nem küldünk, 10 s-onként újraindítjuk */
        s_can_dropped++;
        if ((int32_t)(t - s_next_recover_ms) >= 0) {
            s_next_recover_ms = t + 10000;
            vh_can_recover();
        }
        return true;
    }
    if (vh_can_send(f, 0) != ESP_OK) s_can_dropped++;
    return true;
}

static const mp_module_t *find_uid(uint32_t uid32) { return mp_master_find_uid(&s_b.master, uid32); }

/* ---- vz_bridge → Matter ---- */

static void on_module(void *ctx, const mp_module_t *m, mp_event_t ev)
{
    (void)ctx;
    switch (ev) {
    case MP_EV_NEW: ESP_LOGI(TAG, "új modul: UID32 %08lx → node %u (típus %u)", (unsigned long)m->uid32, m->node_id, m->hw_type); break;
    case MP_EV_ONLINE: mb_on_reachable(m->uid32, true); break;
    case MP_EV_OFFLINE: mb_on_reachable(m->uid32, false); break;
    case MP_EV_BOOTED: {
        /* D22: a Matter-attribútumokban tárolt utolsó állapot a modulnak (a beállítás végén megy ki) */
        vz_mod_t *v = vz_mod(&s_b, m->node_id);
        if (!v) break;
        if (m->hw_type == MP_HW_TYPE_LED) {
            for (uint8_t g = 0; g < VZ_MAX_GROUPS; g++) {
                vz_light_state_t s;
                if (mb_get_light(m->uid32, g, &s)) {
                    v->light[g] = s;
                    v->light_valid[g] = true;
                    v->light_transition_ds[g] = 0;
                }
            }
        } else if (m->hw_type == MP_HW_TYPE_RELAY_24V || m->hw_type == MP_HW_TYPE_RELAY_12V) {
            uint8_t req = 0;
            bool any = false;
            for (uint8_t k = 0; k < MP_RELAY_COUNT; k++) {
                bool on;
                if (mb_get_relay(m->uid32, k, &on)) {
                    any = true;
                    if (on) req |= (uint8_t)(1u << k);
                }
            }
            if (any) {
                v->relay_req = req;
                v->relay_valid = true;
            }
        }
        break;
    }
    default: break;
    }
}

static void on_configured(void *ctx, const mp_module_t *m, const vz_cfg_t *cfg)
{
    (void)ctx;
    mb_on_configured(m->uid32, m->node_id, cfg);
}

static void on_local(void *ctx, const mp_module_t *m, uint8_t index, bool on)
{
    (void)ctx;
    mb_on_local(m->uid32, m->hw_type, index, on);
}

static void on_input_edge(void *ctx, const mp_module_t *m, const mp_input_edge_t *e)
{
    (void)ctx;
    ESP_LOGI(TAG, "bemenet node %u IN%u: %u (sorszám %u, mind 0x%02x, t %u)", m->node_id, e->input, e->state, e->seq,
             e->all, e->time);
}

static void on_gesture(void *ctx, const mp_module_t *m, uint8_t input, vz_gesture_t g, uint8_t count)
{
    (void)ctx;
    static const char *const gname[] = {"lenyomva", "hosszú", "rövid elengedés", "hosszú elengedés", "sorozat vége",
                                        "BE", "KI"};
    ESP_LOGI(TAG, "gesztus node %u IN%u: %s (%u)", m->node_id, input, (unsigned)g < 7 ? gname[g] : "?", count);
    mb_on_gesture(m->uid32, input, g, count);
}

/* A LED-modul mérései (TPDO2, bekapcsolva 5 s-onként) – a `list` kiírja; csak a vzt-feladatból */
static struct {
    uint32_t uid32;
    uint32_t at_ms;
    mp_led_meas_t m;
} s_led_meas[MP_MASTER_MAX_MODULES];

static void on_led_meas(void *ctx, const mp_module_t *m, const mp_led_meas_t *me)
{
    (void)ctx;
    int slot = -1;
    for (int i = 0; i < MP_MASTER_MAX_MODULES; i++) {
        if (s_led_meas[i].uid32 == m->uid32) {
            slot = i;
            break;
        }
        if (slot < 0 && !s_led_meas[i].uid32) slot = i;
    }
    if (slot < 0) return;
    s_led_meas[slot].uid32 = m->uid32;
    s_led_meas[slot].at_ms = now_ms();
    s_led_meas[slot].m = *me;
    ESP_LOGI(TAG, "LED node %u mérés: I %u mA, sín %u mV, VIN %u mV, %d,%d °C", m->node_id, me->current_ma,
             me->rail_mv, me->vin_mv, me->temp / 10, (me->temp < 0 ? -me->temp : me->temp) % 10);
}

/* A bemeneti modul környezeti mérése (HDC3020, TPDO2 env:N s-onként) */
static struct {
    uint32_t uid32;
    uint32_t at_ms;
    int16_t temp; /* 0,01 °C */
    uint16_t rh;  /* 0,01 % */
} s_env[MP_MASTER_MAX_MODULES];

static void on_input_meas(void *ctx, const mp_module_t *m, const mp_input_meas_t *me)
{
    (void)ctx;
    if (me->kind == MP_IN_TPDO2_ANALOG) {
        ESP_LOGI(TAG, "bemenet node %u IN%u: %u mV", m->node_id, me->input, me->mv);
        return;
    }
    if (me->kind != MP_IN_TPDO2_ENV) return;
    int slot = -1;
    for (int i = 0; i < MP_MASTER_MAX_MODULES; i++) {
        if (s_env[i].uid32 == m->uid32) {
            slot = i;
            break;
        }
        if (slot < 0 && !s_env[i].uid32) slot = i;
    }
    if (slot >= 0) {
        s_env[slot].uid32 = m->uid32;
        s_env[slot].at_ms = now_ms();
        s_env[slot].temp = me->temp;
        s_env[slot].rh = me->rh;
    }
    int t = me->temp;
    ESP_LOGI(TAG, "bemeneti node %u környezet: %s%d,%d °C, %u,%u %% RH", m->node_id, t < 0 ? "-" : "",
             (t < 0 ? -t : t) / 100, ((t < 0 ? -t : t) % 100) / 10, me->rh / 100u, (me->rh % 100u) / 10u);
}

bool vzt_input_env(uint32_t uid32, int16_t *temp_cdeg, uint16_t *rh_cpct, uint32_t *age_ms)
{
    for (int i = 0; i < MP_MASTER_MAX_MODULES; i++) {
        if (s_env[i].uid32 != uid32) continue;
        *temp_cdeg = s_env[i].temp;
        *rh_cpct = s_env[i].rh;
        *age_ms = now_ms() - s_env[i].at_ms;
        return true;
    }
    return false;
}

bool vzt_led_meas(uint32_t uid32, mp_led_meas_t *m, uint32_t *age_ms)
{
    for (int i = 0; i < MP_MASTER_MAX_MODULES; i++) {
        if (s_led_meas[i].uid32 != uid32) continue;
        *m = s_led_meas[i].m;
        *age_ms = now_ms() - s_led_meas[i].at_ms;
        return true;
    }
    return false;
}

static void on_emcy(void *ctx, const mp_module_t *m, uint16_t code, uint32_t flags)
{
    (void)ctx;
    ESP_LOGW(TAG, "EMCY node %u: kód 0x%04x, hibabitek 0x%08lx", m->node_id, code, (unsigned long)flags);
}

/* ---- Matter → modul ---- */

bool vzt_light(uint32_t uid32, uint8_t group, const vz_light_state_t *s, uint16_t transition_ds)
{
    qmsg_t q = {.kind = Q_LIGHT, .index = group, .transition_ds = transition_ds, .uid32 = uid32, .light = *s};
    return s_q && xQueueSend(s_q, &q, 0) == pdTRUE;
}

bool vzt_relay(uint32_t uid32, uint8_t k, bool on)
{
    qmsg_t q = {.kind = Q_RELAY, .index = k, .on = on, .uid32 = uid32};
    return s_q && xQueueSend(s_q, &q, 0) == pdTRUE;
}

void vzt_set_ha_online(bool online)
{
    qmsg_t q = {.kind = Q_HA, .on = online};
    if (s_q) xQueueSend(s_q, &q, 0);
}

bool vzt_call(vzt_fn_t fn, void *arg, uint32_t timeout_ms)
{
    if (!s_q) return false;
    qmsg_t q = {.kind = Q_CALL, .fn = fn, .arg = arg, .done = xSemaphoreCreateBinary()};
    if (!q.done) return false;
    bool ok = xQueueSend(s_q, &q, pdMS_TO_TICKS(timeout_ms)) == pdTRUE &&
              xSemaphoreTake(q.done, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
    if (ok) vSemaphoreDelete(q.done); /* ha lejárt, a feladat még használhatja – inkább szivárog */
    return ok;
}

static void handle(const qmsg_t *q)
{
    switch (q->kind) {
    case Q_LIGHT: {
        const mp_module_t *m = find_uid(q->uid32);
        if (m) vz_light_set(&s_b, m->node_id, q->index, &q->light, q->transition_ds);
        break;
    }
    case Q_RELAY: {
        const mp_module_t *m = find_uid(q->uid32);
        if (m) vz_relay_set(&s_b, m->node_id, q->index, q->on, 0);
        break;
    }
    case Q_HA: vz_set_ha_online(&s_b, q->on); break;
    case Q_CALL:
        q->fn(&s_b, q->arg);
        xSemaphoreGive(q->done);
        break;
    default: break;
    }
}

/* ---- a feladat ---- */

#define NS_RULES "vz_rules"

static void load_rules(void)
{
    nvs_handle_t h;
    char text[256];
    size_t l = sizeof text;
    if (nvs_open(NS_RULES, NVS_READONLY, &h) != ESP_OK) return;
    if (nvs_get_str(h, "rules", text, &l) == ESP_OK) {
        char err[96];
        if (!vz_set_rules(&s_b, text, err, sizeof err)) ESP_LOGW(TAG, "a tárolt szabályok hibásak: %s", err);
    }
    nvs_close(h);
}

static void task(void *arg)
{
    (void)arg;
    uint32_t next = now_ms();
    for (;;) {
        /* sor: Matter-parancsok, konzol */
        qmsg_t q;
        TickType_t wait = pdMS_TO_TICKS(VZT_TICK_MS);
        if (wait == 0) wait = 1; /* különben sosem alszik → a task watchdog jelez */
        while (xQueueReceive(s_q, &q, wait) == pdTRUE) {
            handle(&q);
            wait = 0;
        }
        uint32_t t = now_ms();
        /* CAN */
        mp_frame_t f;
        while (s_can_ok && vh_can_recv(&f, 0)) vz_rx(&s_b, &f, t);
        /* virtuális modulok */
        sim_tick(t);
        while (s_simq_tail != s_simq_head) {
            f = s_simq[s_simq_tail];
            s_simq_tail = (s_simq_tail + 1) % SIMQ_LEN;
            vz_rx(&s_b, &f, t);
        }
        if ((int32_t)(t - next) >= 0) {
            vz_tick(&s_b, t);
            next = t + VZT_TICK_MS;
        }
    }
}

void vzt_start(void)
{
    s_q = xQueueCreate(VZT_QLEN, sizeof(qmsg_t));
    s_b.hw = (vz_hw_t){
        .ctx = NULL,
        .can_send = can_send,
        .nvs_node_lookup = nvs_node_lookup,
        .nvs_node_store = nvs_node_store,
        .nvs_node_used = nvs_node_used,
        .cfg_load = cb_cfg_load,
        .cfg_store = cb_cfg_store,
        .on_module = on_module,
        .on_configured = on_configured,
        .on_local = on_local,
        .on_gesture = on_gesture,
        .on_input_edge = on_input_edge,
        .on_led_meas = on_led_meas,
        .on_input_meas = on_input_meas,
        .on_emcy = on_emcy,
    };
    load_rules();
    vz_init(&s_b, now_ms());

    esp_err_t e = vh_can_start(VH_CAN_NORMAL, MP_BITRATE);
    s_can_ok = e == ESP_OK;
    if (!s_can_ok) ESP_LOGW(TAG, "CAN nem indult (%s) – csak virtuális modulok", esp_err_to_name(e));

    /* a tárolt virtuális modulok */
    nvs_handle_t h;
    uint8_t n = 0;
    if (nvs_open(NS_SIM, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, "led", &n);
        nvs_close(h);
    }
    for (uint8_t i = 0; i < n && i < VZT_MAX_SIM; i++) vzt_sim_add_led(&s_b, false);

    xTaskCreate(task, "vzt", 6144, NULL, 6, NULL);
}

/* a konzolnak */
uint32_t vzt_can_dropped(void) { return s_can_dropped; }
bool vzt_can_ok(void) { return s_can_ok; }
