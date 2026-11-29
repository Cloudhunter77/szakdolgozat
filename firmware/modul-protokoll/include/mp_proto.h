/*
 * Modul-protokoll (D31, D127) – közös definíciók és keretkódolás.
 *
 * Hardverfüggetlen C99: ugyanezt fordítja az STM32 modulmag (bxCAN) és az ESP32-C6 vezérlő (TWAI).
 * A CAN-vezérlő kezelése (keret küldése/fogadása) az alkalmazás dolga; a könyvtár csak mp_frame_t-t lát.
 *
 * Azonosítók (11 bites, CANopen-mintára: 4 bit funkció + 7 bit node-ID, a kisebb ID az erősebb):
 *   0x000          NMT        vezérlő → modulok   [parancs, node (0 = mind), ...]
 *   0x080 + n      EMCY       modul → vezérlő     [kód (u16), hibabitek (u32)]
 *   0x180 + n      TPDO1      modul → vezérlő     állapot / esemény (modultípusonként)
 *   0x200 + n      RPDO1      vezérlő → modul     parancs (modultípusonként)
 *   0x280 + n      TPDO2      modul → vezérlő     mérések (modultípusonként)
 *   0x300 + n      RPDO2      vezérlő → modul     beállítás (modultípusonként)
 *   0x580 + n      SDO-válasz modul → vezérlő     regiszterelérés válasza
 *   0x600 + n      SDO-kérés  vezérlő → modul     regiszter olvasása / írása
 *   0x700          HB         vezérlő → mind      a vezérlő heartbeatje
 *   0x700 + n      HB         modul → vezérlő     [állapot, hibabitek (u32)]
 *
 * Címkiosztás (29 bites ID, D127 – „hello” az F1-ben, később LSS Fastscan lehet):
 *   HELLO   ID = uid32 & 0x0FFFFFFF              modul → vezérlő  [típus|flagek, hw_rev, fw_major, fw_minor, uid32]
 *   ASSIGN  ID = 0x10000000 | (uid32 & 0x0FFFFFFF) vezérlő → modul [node-ID, uid32]
 *   uid32 = CRC-32 a 96 bites STM32 UID 12 bájtjára. A teljes UID a regisztertáblából olvasható.
 *
 * Többbájtos mezők: little-endian.
 */
#ifndef MP_PROTO_H
#define MP_PROTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MP_PROTO_VERSION 1u
#define MP_BITRATE 500000u /* bit/s – fordítási konstans (D127) */

/* Időzítések (ms) */
#define MP_HB_PERIOD_MS 1000u      /* heartbeat mindkét irányban */
#define MP_TIMEOUT_MS 3000u        /* ennyi heartbeat nélkül „nem elérhető” */
#define MP_HELLO_PERIOD_MS 1000u   /* hello ismétlése, amíg nincs node-ID */
#define MP_HELLO_JITTER_MS 250u    /* véletlen késleltetés 0..ennyi (ütközés ellen) */
#define MP_SDO_TIMEOUT_MS 100u     /* a vezérlő eddig vár a regiszter-válaszra */

/* Funkciókódok (az ID felső 4 bitje) */
enum {
    MP_FUNC_NMT = 0x0,
    MP_FUNC_EMCY = 0x1,
    MP_FUNC_TPDO1 = 0x3,
    MP_FUNC_RPDO1 = 0x4,
    MP_FUNC_TPDO2 = 0x5,
    MP_FUNC_RPDO2 = 0x6,
    MP_FUNC_SDO_TX = 0xB, /* modul → vezérlő (válasz) */
    MP_FUNC_SDO_RX = 0xC, /* vezérlő → modul (kérés) */
    MP_FUNC_HB = 0xE,
};

#define MP_ID(func, node) ((((uint32_t)(func)) << 7) | ((uint32_t)(node) & 0x7Fu))
#define MP_ID_FUNC(id) ((uint8_t)(((id) >> 7) & 0x0Fu))
#define MP_ID_NODE(id) ((uint8_t)((id) & 0x7Fu))

#define MP_NODE_CONTROLLER 0u
#define MP_NODE_MIN 1u
#define MP_NODE_MAX 127u

/* 29 bites ID-k a címkiosztáshoz */
#define MP_EXT_ASSIGN_BIT 0x10000000u
#define MP_EXT_HASH_MASK 0x0FFFFFFFu

/* NMT-parancsok (data[0]); data[1] = cél node (0 = mind) */
enum {
    MP_NMT_RESET_NODE = 0x81, /* MCU újraindítása */
    MP_NMT_RESET_COMM = 0x82, /* node-ID elfelejtése, újra hello */
    MP_NMT_BOOTLOADER = 0x90, /* belépés a bootloaderbe (#37) */
    MP_NMT_IDENTIFY = 0x91,   /* azonosítás: villogás data[2] másodpercig (0 = ki) */
};

/* Heartbeat-állapot (data[0]) – CANopen-értékek, ahol van megfelelő */
enum {
    MP_STATE_BOOTUP = 0x00,
    MP_STATE_OPERATIONAL = 0x05,
    MP_STATE_BOOTLOADER = 0x40,
    MP_STATE_ERROR = 0x41, /* a modul fut, de a kimenetei hiba miatt KI */
};

/* SDO-szerű regiszterelérés. Kérés: [op, cím (u16), méret, érték (u32)]
 * Válasz: [op | 0x40 vagy MP_SDO_ERR, cím (u16), méret vagy hibakód, érték (u32)] */
enum {
    MP_SDO_READ = 0x01,
    MP_SDO_WRITE = 0x02,
    MP_SDO_READ_OK = 0x41,
    MP_SDO_WRITE_OK = 0x42,
    MP_SDO_ERR = 0x7F,
};

/* SDO-hibakódok (a válasz data[3]-ja, ha op = MP_SDO_ERR) */
enum {
    MP_SDO_E_OK = 0,
    MP_SDO_E_NO_REG = 1,     /* nincs ilyen regiszter */
    MP_SDO_E_READ_ONLY = 2,  /* csak olvasható */
    MP_SDO_E_WRITE_ONLY = 3, /* csak írható */
    MP_SDO_E_VALUE = 4,      /* érvénytelen érték */
    MP_SDO_E_FAIL = 5,       /* a művelet nem sikerült (pl. a hardver nem engedi) */
    MP_SDO_E_BAD_REQ = 6,    /* hibás kérés */
    MP_SDO_E_TIMEOUT = 0xFE, /* csak a vezérlőn belül: nem jött válasz */
};

/* Egy CAN-keret, hardverfüggetlenül */
typedef struct {
    uint32_t id;  /* 11 vagy 29 bites azonosító */
    uint8_t ext;  /* 1 = 29 bites */
    uint8_t len;  /* 0..8 */
    uint8_t data[8];
} mp_frame_t;

/* A HELLO-keret tartalma */
typedef struct {
    uint32_t uid32;
    uint8_t hw_type;  /* HW-ID sáv (0..15) */
    uint8_t hw_rev;
    uint8_t fw_major;
    uint8_t fw_minor;
    uint8_t proto;      /* MP_PROTO_VERSION */
    bool bootloader;    /* a bootloader küldi (nincs érvényes alkalmazás vagy frissítés folyik) */
} mp_hello_t;

/* ---- segédfüggvények ---- */

uint32_t mp_crc32(const void *data, size_t len);

static inline void mp_put_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static inline void mp_put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static inline uint16_t mp_get_u16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static inline uint32_t mp_get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Igaz, ha a `t` időpont elérkezett (a 32 bites ms-számláló átfordulását is kezeli) */
static inline bool mp_due(uint32_t now, uint32_t t) { return (int32_t)(now - t) >= 0; }

/* ---- keretek összeállítása ---- */

void mp_make_nmt(mp_frame_t *f, uint8_t cmd, uint8_t node, uint8_t arg);
void mp_make_hb(mp_frame_t *f, uint8_t node, uint8_t state, uint32_t err_flags);
void mp_make_hello(mp_frame_t *f, const mp_hello_t *h);
void mp_make_assign(mp_frame_t *f, uint32_t uid32, uint8_t node);
void mp_make_sdo(mp_frame_t *f, uint8_t func, uint8_t node, uint8_t op, uint16_t addr, uint8_t size_or_err,
                 uint32_t value);
void mp_make_emcy(mp_frame_t *f, uint8_t node, uint16_t code, uint32_t err_flags);
/* PDO: func = MP_FUNC_TPDO1/2 vagy MP_FUNC_RPDO1/2; len <= 8 */
bool mp_make_pdo(mp_frame_t *f, uint8_t func, uint8_t node, const uint8_t *data, uint8_t len);

/* ---- keretek értelmezése ---- */

bool mp_parse_hello(const mp_frame_t *f, mp_hello_t *h);
/* ASSIGN-keret: igaz, ha az; *uid32, *node kitöltve */
bool mp_parse_assign(const mp_frame_t *f, uint32_t *uid32, uint8_t *node);

#ifdef __cplusplus
}
#endif

#endif /* MP_PROTO_H */
