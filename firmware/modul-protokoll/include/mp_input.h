/*
 * Modul-protokoll – általános bemeneti modul (HW_TYPE 3): regiszterek és PDO-keretek.
 * JAVASLAT (Balázs jóváhagyására vár) – a D131 szerint: a modul pergésmentesít és éleket küld időbélyeggel,
 * a jelentés (gomb rövid/hosszú/dupla nyomása, ajtó, mozgás) a vezérlőn van.
 *
 *   TPDO1 (0x180+n)  modul → vezérlő  [bemenet, új állapot, idő u16 (ms), összes állapot, sorszám]  – élenként
 *   TPDO2 (0x280+n)  modul → vezérlő  [0, hőmérséklet i16 (0,01 °C), páratartalom u16 (0,01 %)]  – HDC3020
 *                                     [1, bemenet, feszültség u16 (mV)]                         – analóg bemenet
 */
#ifndef MP_INPUT_H
#define MP_INPUT_H

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MP_HW_TYPE_INPUT 3u
#define MP_INPUT_COUNT 7u /* IN0–IN6 (PA0–PA6) – D100 */

/* ---- regiszterek (0x3000–0x3FFF) ---- */
#define MP_REG_IN_COUNT 0x3000      /* u8  R   7 */
#define MP_REG_IN_STATE 0x3001      /* u8  R   a pergésmentesített állapotok (bit0 = IN0), invertálás után */
#define MP_REG_IN_CONFIGURED 0x3002 /* u8  RW  a vezérlő 1-et ír a beállítás végén; addig nincs TPDO */
#define MP_REG_IN_INVERT 0x3003     /* u8  RW  bitmaszk: ezek a bemenetek fordított logikájúak (pl. Hall: LOW = zárva) */
#define MP_REG_ENV_PERIOD 0x3004    /* u16 RW  s, a HDC3020 mérésének küldése (0 = soha; alap 60) */
#define MP_REG_ENV_TEMP 0x3005      /* i16 R   0,01 °C */
#define MP_REG_ENV_RH 0x3006        /* u16 R   0,01 % */
#define MP_REG_IN_MODE 0x3010       /* +i u8  RW  MP_IN_MODE_* */
#define MP_REG_IN_DEBOUNCE 0x3020   /* +i u16 RW  ms (1–5000, alap 30) */
#define MP_REG_IN_ANALOG 0x3030     /* +i u16 R   mV a lábon (az osztó előtti értéket a vezérlő számolja) */
#define MP_REG_IN_ANALOG_DELTA 0x3040 /* +i u16 RW  mV: ennyi változásnál TPDO2 (0 = nem küld) */
#define MP_REG_IN_EDGES 0x3050      /* +i u32 R   élek száma az indulás óta */

enum { MP_IN_MODE_OFF = 0, MP_IN_MODE_DIGITAL = 1, MP_IN_MODE_ANALOG = 2 };

typedef struct {
    uint8_t input;   /* 0–6 */
    uint8_t state;   /* 0/1, invertálás után */
    uint16_t time;   /* a modul ms-számlálójának alsó 16 bitje az él pillanatában */
    uint8_t all;     /* az összes bemenet állapota */
    uint8_t seq;     /* sorszám (elveszett keret észlelésére) */
} mp_input_edge_t;

void mp_input_encode_edge(const mp_input_edge_t *e, uint8_t *data, uint8_t *len);
bool mp_input_decode_edge(const uint8_t *data, uint8_t len, mp_input_edge_t *e);

enum { MP_IN_TPDO2_ENV = 0, MP_IN_TPDO2_ANALOG = 1 };

typedef struct {
    uint8_t kind; /* MP_IN_TPDO2_* */
    int16_t temp; /* ENV: 0,01 °C */
    uint16_t rh;  /* ENV: 0,01 % */
    uint8_t input; /* ANALOG */
    uint16_t mv;   /* ANALOG */
} mp_input_meas_t;

void mp_input_encode_meas(const mp_input_meas_t *m, uint8_t *data, uint8_t *len);
bool mp_input_decode_meas(const uint8_t *data, uint8_t len, mp_input_meas_t *m);

#ifdef __cplusplus
}
#endif

#endif /* MP_INPUT_H */
