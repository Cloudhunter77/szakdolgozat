/*
 * Modul-protokoll – a vezérlő (ESP32-C6) oldala.
 *
 * Használat:
 *   1. töltsd ki a konfigurációs mezőket (send, NVS- és eseménycallbackek);
 *   2. mp_master_init(&m, most) – NMT RESET_COMM-ot küld: minden modul újra bejelentkezik (HELLO);
 *   3. minden beérkező keretre mp_master_rx(&m, &f, most);
 *   4. rendszeresen (pl. 10 ms-onként) mp_master_tick(&m, most).
 *
 * Címkiosztás: HELLO → a UID32-höz tartozó node-ID az NVS-ből (ha nincs: a legkisebb szabad, és eltárolja)
 * → ASSIGN. A modul első heartbeatje után: MP_EV_ONLINE, majd MP_EV_BOOTED (a modul (újra)indult → a vezérlő
 * visszaküldi neki a hiteles állapotot, D22). 3 s heartbeat nélkül: MP_EV_OFFLINE (Matter: Reachable = false).
 */
#ifndef MP_MASTER_H
#define MP_MASTER_H

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MP_MASTER_MAX_MODULES
#define MP_MASTER_MAX_MODULES 16
#endif

typedef struct {
    uint32_t uid32;
    uint8_t node_id;
    uint8_t hw_type, hw_rev;
    uint8_t fw_major, fw_minor;
    uint8_t proto;
    bool bootloader;
    bool online;
    bool booted_pending; /* HELLO jött, az első heartbeatnél MP_EV_BOOTED */
    uint8_t state;       /* utolsó heartbeat-állapot */
    uint32_t err_flags;
    uint32_t last_seen_ms;
    /* egy folyamatban lévő regiszterkérés */
    bool sdo_pending;
    uint8_t sdo_op;
    uint16_t sdo_addr;
    uint32_t sdo_deadline_ms;
} mp_module_t;

typedef enum {
    MP_EV_NEW,     /* először látott modul (még nem volt az NVS-ben) – a HELLO után */
    MP_EV_ONLINE,  /* a modul elérhető (első heartbeat) */
    MP_EV_BOOTED,  /* a modul (újra)indult: küldd vissza az állapotát */
    MP_EV_OFFLINE, /* 3 s-ig nem jött heartbeat */
    MP_EV_ERRORS,  /* változtak a hibabitek vagy az állapot (heartbeat) */
} mp_event_t;

typedef struct mp_master {
    /* ---- konfiguráció ---- */
    void *ctx;
    bool (*send)(void *ctx, const mp_frame_t *f);
    /* NVS (opcionális): UID32 → node-ID. lookup: 0, ha nincs. node_used: foglalt-e a node-ID egy (most
     * nem látott) ismert modulnak. Ha NULL, csak a RAM-beli tábla számít. */
    uint8_t (*nvs_lookup)(void *ctx, uint32_t uid32);
    void (*nvs_store)(void *ctx, uint32_t uid32, uint8_t node);
    bool (*nvs_node_used)(void *ctx, uint8_t node);

    void (*on_event)(void *ctx, const mp_module_t *mod, mp_event_t ev);
    /* TPDO1/2 (func = MP_FUNC_TPDO1/2) */
    void (*on_pdo)(void *ctx, const mp_module_t *mod, uint8_t func, const uint8_t *data, uint8_t len);
    void (*on_emcy)(void *ctx, const mp_module_t *mod, uint16_t code, uint32_t err_flags);
    /* regiszterválasz: err = MP_SDO_E_* (0 = rendben; MP_SDO_E_TIMEOUT, ha nem jött válasz) */
    void (*on_sdo)(void *ctx, const mp_module_t *mod, uint8_t op, uint16_t addr, uint32_t value, uint8_t err);

    /* ---- belső állapot ---- */
    mp_module_t modules[MP_MASTER_MAX_MODULES];
    size_t count;
    uint32_t next_hb_ms;
} mp_master_t;

void mp_master_init(mp_master_t *m, uint32_t now_ms);
void mp_master_rx(mp_master_t *m, const mp_frame_t *f, uint32_t now_ms);
void mp_master_tick(mp_master_t *m, uint32_t now_ms);

mp_module_t *mp_master_find(mp_master_t *m, uint8_t node);
mp_module_t *mp_master_find_uid(mp_master_t *m, uint32_t uid32);

/* Regiszter olvasása / írása (aszinkron, a válasz az on_sdo-ban). Modulonként egyszerre egy kérés:
 * false, ha a modul ismeretlen, offline, vagy már vár egy válaszra. */
bool mp_master_read(mp_master_t *m, uint8_t node, uint16_t addr, uint32_t now_ms);
bool mp_master_write(mp_master_t *m, uint8_t node, uint16_t addr, uint32_t value, uint32_t now_ms);

/* RPDO küldése (pdo = 1 vagy 2) */
bool mp_master_send_rpdo(mp_master_t *m, uint8_t node, uint8_t pdo, const uint8_t *data, uint8_t len);

/* NMT-parancs (node = 0: mind) */
bool mp_master_nmt(mp_master_t *m, uint8_t cmd, uint8_t node, uint8_t arg);

#ifdef __cplusplus
}
#endif

#endif /* MP_MASTER_H */
