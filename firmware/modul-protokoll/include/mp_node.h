/*
 * Modul-protokoll – a modul (STM32 modulmag) oldala.
 *
 * Használat:
 *   1. töltsd ki az mp_node_t konfigurációs mezőit (uid, hw_*, fw_*, send, regs, callbackek);
 *   2. mp_node_init(&n, most);
 *   3. minden beérkező keretre mp_node_rx(&n, &f, most);
 *   4. rendszeresen (pl. 1–10 ms-onként) mp_node_tick(&n, most).
 *
 * Életciklus: induláskor nincs node-ID → HELLO 1 s-onként (véletlen késleltetéssel), amíg a vezérlő ASSIGN-nal
 * nem ad címet. Utána heartbeat 1 s-onként. Ha a vezérlő heartbeatje 3 s-ig elmarad, a modul a címét és a
 * kimeneteit megtartja (D22) – az on_controller(false) jelez. NMT RESET_COMM után újra HELLO.
 * A modul nem tárol semmit a flashben (a UID → node-ID tábla a vezérlőé).
 */
#ifndef MP_NODE_H
#define MP_NODE_H

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { MP_ACC_R = 1, MP_ACC_W = 2, MP_ACC_RW = 3 };

/* Egy regiszter a modul saját táblájában. Ha ptr != NULL, a könyvtár közvetlenül olvas/ír `size` bájtot
 * (little-endian gépen, mint a Cortex-M és a RISC-V); különben a read/write függvények hívódnak.
 * A függvények MP_SDO_E_* kódot adnak vissza (0 = rendben). */
typedef struct {
    uint16_t addr;
    uint8_t size;   /* 1, 2 vagy 4 */
    uint8_t access; /* MP_ACC_* */
    void *ptr;
    uint8_t (*read)(void *ctx, uint16_t addr, uint32_t *value);
    uint8_t (*write)(void *ctx, uint16_t addr, uint32_t value);
} mp_reg_t;

typedef struct mp_node {
    /* ---- konfiguráció (init előtt) ---- */
    uint8_t uid[12]; /* STM32: UID_BASE, 96 bit */
    uint8_t hw_type, hw_rev;
    uint8_t fw_major, fw_minor;
    bool bootloader;

    const mp_reg_t *regs; /* a modul saját regiszterei (a közöseket a könyvtár adja) */
    size_t reg_count;

    void *ctx; /* a callbackek első paramétere */
    /* Keret küldése; false, ha a TX-sor tele (akkor a könyvtár később újrapróbálja a HELLO/HB-t) */
    bool (*send)(void *ctx, const mp_frame_t *f);
    /* RPDO1/RPDO2 a vezérlőtől (func = MP_FUNC_RPDO1/2) */
    void (*on_pdo)(void *ctx, uint8_t func, const uint8_t *data, uint8_t len);
    /* NMT, amit az alkalmazásnak kell végrehajtania: RESET_NODE, BOOTLOADER, IDENTIFY (arg = mp) */
    void (*on_nmt)(void *ctx, uint8_t cmd, uint8_t arg);
    /* a vezérlő heartbeatje megjött (true) / elmaradt (false) – opcionális */
    void (*on_controller)(void *ctx, bool present);
    /* node-ID megkapva (node != 0) vagy elfelejtve (0) – opcionális */
    void (*on_node_id)(void *ctx, uint8_t node);

    /* ---- belső állapot ---- */
    uint32_t uid32;
    uint8_t node_id; /* 0 = nincs */
    uint8_t state;   /* MP_STATE_* a heartbeatben */
    uint32_t err_flags;
    uint16_t hb_period_ms;
    uint32_t next_hello_ms;
    uint32_t next_hb_ms;
    uint32_t last_ctrl_hb_ms;
    bool ctrl_present;
    uint32_t rng;
} mp_node_t;

void mp_node_init(mp_node_t *n, uint32_t now_ms);
void mp_node_rx(mp_node_t *n, const mp_frame_t *f, uint32_t now_ms);
void mp_node_tick(mp_node_t *n, uint32_t now_ms);

/* TPDO küldése (pdo = 1 vagy 2). false, ha nincs node-ID vagy nem ment ki. */
bool mp_node_send_tpdo(mp_node_t *n, uint8_t pdo, const uint8_t *data, uint8_t len);

/* Hibabitek beállítása / törlése. Új hibabit → azonnali EMCY; minden változás → azonnali heartbeat. */
void mp_node_set_errors(mp_node_t *n, uint32_t set_mask, uint32_t clear_mask, uint16_t emcy_code);

/* Heartbeat-állapot (pl. MP_STATE_ERROR, ha a kimenetek hiba miatt KI) */
void mp_node_set_state(mp_node_t *n, uint8_t state);

#ifdef __cplusplus
}
#endif

#endif /* MP_NODE_H */
