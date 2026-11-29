/*
 * Modul-protokoll – relémodul (HW_TYPE 2: 24 V-os tekercs, 4: 12 V-os tekercs): regiszterek és PDO-keretek.
 * JAVASLAT (Balázs jóváhagyására vár) – a D131 szerint: a modul tartatja be a reteszelést és a leghosszabb
 * BE-időt (a vezérlő kiesésekor is), az értékeket a vezérlő adja (D128).
 *
 *   RPDO1 (0x200+n)  vezérlő → modul  [maszk, értékek, (BE-idő u16, 0,1 s; 0 = nincs)]
 *   TPDO1 (0x180+n)  modul → vezérlő  [állapot, flagek, kért állapot]  – változáskor
 *
 * Reteszelt pár (pl. redőny fel/le): a kettő soha nincs egyszerre BE. Ha a pár egyik tagja BE, és a másikat
 * kérik, a modul előbb kikapcsolja az elsőt, és csak a holtidő után kapcsolja be a másikat (motorvédelem).
 */
#ifndef MP_RELAY_H
#define MP_RELAY_H

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MP_HW_TYPE_RELAY_24V 2u
#define MP_HW_TYPE_RELAY_12V 4u
#define MP_RELAY_COUNT 4u

/* ---- regiszterek (0x2000–0x2FFF) ---- */
#define MP_REG_RELAY_COUNT 0x2000      /* u8  R   4 */
#define MP_REG_RELAY_STATE 0x2001      /* u8  R   a kimenetek (bit0 = K1) */
#define MP_REG_RELAY_INTERLOCK 0x2002  /* u8  RW  bit0: K1–K2 reteszelt pár, bit1: K3–K4 */
#define MP_REG_RELAY_DEADTIME 0x2003   /* u16 RW  ms, a reteszelt pár irányváltásakor mindkettő KI (alap 500) */
#define MP_REG_RELAY_CONFIGURED 0x2004 /* u8  RW  a vezérlő 1-et ír a beállítás végén; addig minden KI (D128) */
#define MP_REG_RELAY_MAX_ON 0x2010     /* +k u32 RW  ms, ennyi után a relé magától KI (0 = nincs korlát) */
#define MP_REG_RELAY_SWITCHES 0x2020   /* +k u32 R   kapcsolások száma az indulás óta */

/* ---- TPDO1 flagek ---- */
#define MP_RELAY_F_CONFIGURED (1u << 0)
#define MP_RELAY_F_TIMEOUT (1u << 1)   /* egy relé a max. BE-idő vagy a parancs BE-ideje miatt kapcsolt KI */
#define MP_RELAY_F_INTERLOCK (1u << 2) /* egy kérést a reteszelés miatt elutasított (a pár mindkét tagja BE) */
#define MP_RELAY_F_WAITING (1u << 3)   /* irányváltás: a holtidő telik */
#define MP_RELAY_F_NO_COIL_V (1u << 4) /* a tekercsfeszültség (VIN) kevés: a relé nem húzna meg biztosan */

typedef struct {
    uint8_t mask;        /* mely relékre vonatkozik (bit0 = K1) */
    uint8_t values;      /* BE = 1 */
    uint16_t on_time_ds; /* a BE-kapcsolt relék ennyi után KI (0,1 s; 0 = nincs) – pl. kapunyitó-impulzus */
} mp_relay_cmd_t;

typedef struct {
    uint8_t state;     /* a tényleges kimenetek */
    uint8_t flags;     /* MP_RELAY_F_* */
    uint8_t requested; /* a kért állapot (a holtidő alatt eltér) */
} mp_relay_status_t;

bool mp_relay_encode_cmd(const mp_relay_cmd_t *c, uint8_t *data, uint8_t *len);
bool mp_relay_decode_cmd(const uint8_t *data, uint8_t len, mp_relay_cmd_t *c);
void mp_relay_encode_status(const mp_relay_status_t *s, uint8_t *data, uint8_t *len);
bool mp_relay_decode_status(const uint8_t *data, uint8_t len, mp_relay_status_t *s);

#ifdef __cplusplus
}
#endif

#endif /* MP_RELAY_H */
