/*
 * Vezérlő – a modulbusz és a Matter-oldal közötti réteg (hardver- és Matter-független; #36).
 *
 *   - mp_master: címkiosztás, heartbeat, modultábla (D127);
 *   - modul (újra)indulásakor (BOOTED) a beállítás leküldése regiszterírásokkal, a végén …_CONFIGURED = 1,
 *     utána a kimenetek utolsó ismert állapota (D22, D128) – LED: lámpák, relé: kimenetek;
 *   - vz_light_set() / vz_relay_set(): a Matter-oldal parancsai (színkeverés – D131);
 *   - a bemeneti modul éleiből gesztusok (D131), és ha a HA nem elérhető, helyi szabályok (D132);
 *   - a Matter-réteg felé: modul-események (NEW → endpointok, ONLINE/OFFLINE → Reachable), állapotok, mérések.
 * A beállítás az NVS-ben szövegként van, modulonként (kulcs: UID32) – vz_config.h.
 */
#ifndef VZ_BRIDGE_H
#define VZ_BRIDGE_H

#include "mp_input.h"
#include "mp_led.h"
#include "mp_master.h"
#include "mp_relay.h"
#include "vz_config.h"
#include "vz_input.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VZ_QUEUE_LEN 48
#define VZ_SDO_RETRIES 3
#define VZ_CFG_TEXT_MAX 200

typedef struct {
    void *ctx;
    bool (*can_send)(void *ctx, const mp_frame_t *f);
    /* UID32 → node-ID az NVS-ben (mp_master, D127) */
    uint8_t (*nvs_node_lookup)(void *ctx, uint32_t uid32);
    void (*nvs_node_store)(void *ctx, uint32_t uid32, uint8_t node);
    bool (*nvs_node_used)(void *ctx, uint8_t node);
    /* a modul beállítása szövegként az NVS-ben; false, ha nincs */
    bool (*cfg_load)(void *ctx, uint32_t uid32, char *buf, size_t len);
    void (*cfg_store)(void *ctx, uint32_t uid32, const char *text);

    /* a Matter-réteg felé (mind opcionális) */
    void (*on_module)(void *ctx, const mp_module_t *mod, mp_event_t ev);
    void (*on_configured)(void *ctx, const mp_module_t *mod, const vz_cfg_t *cfg);
    void (*on_led_status)(void *ctx, const mp_module_t *mod, const mp_led_status_t *st);
    void (*on_led_meas)(void *ctx, const mp_module_t *mod, const mp_led_meas_t *m);
    void (*on_relay_status)(void *ctx, const mp_module_t *mod, const mp_relay_status_t *st);
    void (*on_gesture)(void *ctx, const mp_module_t *mod, uint8_t input, vz_gesture_t g, uint8_t count);
    void (*on_input_meas)(void *ctx, const mp_module_t *mod, const mp_input_meas_t *m);
    /* minden beérkező bemeneti él (naplózáshoz), a gesztusgép előtt */
    void (*on_input_edge)(void *ctx, const mp_module_t *mod, const mp_input_edge_t *e);
    /* egy helyi szabály (D132) megváltoztatta egy kimenet állapotát → a Matter-attribútumot frissíteni kell */
    void (*on_local)(void *ctx, const mp_module_t *mod, uint8_t index, bool on);
    void (*on_emcy)(void *ctx, const mp_module_t *mod, uint16_t code, uint32_t err_flags);
} vz_hw_t;

typedef enum { VZ_Q_WRITE, VZ_Q_LIGHT, VZ_Q_RELAY } vz_qkind_t;

typedef struct {
    uint8_t kind;  /* vz_qkind_t */
    uint8_t group; /* VZ_Q_LIGHT */
    uint16_t addr; /* VZ_Q_WRITE */
    uint32_t value;
} vz_qitem_t;

typedef struct {
    bool has_cfg;
    bool configured; /* a leküldés lefutott */
    vz_cfg_t cfg;
    /* LED */
    vz_light_state_t light[VZ_MAX_GROUPS];
    bool light_valid[VZ_MAX_GROUPS];
    uint16_t light_transition_ds[VZ_MAX_GROUPS];
    /* relé */
    uint8_t relay_req;
    bool relay_valid;
    /* bemenet */
    vz_input_state_t in;
    /* sor: regiszterírások és parancsok, sorban (modulonként egy SDO-kérés lehet úton) */
    vz_qitem_t q[VZ_QUEUE_LEN];
    uint8_t qhead, qtail;
    bool waiting;
    uint8_t retries;
    uint16_t errors; /* elutasított írások (diagnosztika) */
} vz_mod_t;

typedef struct {
    vz_hw_t hw;
    mp_master_t master;
    vz_mod_t mod[MP_MASTER_MAX_MODULES]; /* a master.modules[] indexével */
    vz_rule_t rules[VZ_MAX_RULES];
    uint8_t nrules;
    bool ha_online; /* a Matter-réteg állítja; ha hamis, a helyi szabályok futnak (D132) */
    uint32_t now_ms;
} vz_bridge_t;

void vz_init(vz_bridge_t *b, uint32_t now_ms); /* a b->hw-t előtte töltsd ki */
void vz_rx(vz_bridge_t *b, const mp_frame_t *f, uint32_t now_ms);
void vz_tick(vz_bridge_t *b, uint32_t now_ms);

/* LED: Matter-lámpa állapota (transition_ds: Matter TransitionTime, 0,1 s). false, ha nincs ilyen lámpa. */
bool vz_light_set(vz_bridge_t *b, uint8_t node, uint8_t group, const vz_light_state_t *s, uint16_t transition_ds);
/* Relé: k = 0–3; pulse_ds: impulzus 0,1 s-ban (0 = nincs) */
bool vz_relay_set(vz_bridge_t *b, uint8_t node, uint8_t k, bool on, uint16_t pulse_ds);

/* Beállítás szövegből (a modul típusa szerint), futás közben: ellenőrzi, eltárolja (cfg_store), leküldi */
bool vz_set_config(vz_bridge_t *b, uint8_t node, const char *text, char *err, size_t errlen);
/* Helyi szabályok (D132) szövegből (az NVS-be a hívó teszi) */
bool vz_set_rules(vz_bridge_t *b, const char *text, char *err, size_t errlen);
static inline void vz_set_ha_online(vz_bridge_t *b, bool online) { b->ha_online = online; }

vz_mod_t *vz_mod(vz_bridge_t *b, uint8_t node);

#ifdef __cplusplus
}
#endif

#endif /* VZ_BRIDGE_H */
