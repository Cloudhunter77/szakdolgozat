/*
 * Modul-protokoll – LED-modul (HW_TYPE 1): regiszterek és PDO-keretek (D131, D133).
 *
 * A határ (D131): a modul csatornákat ismer, lámpát nem. A vezérlő keveri ki a színt (CCT/RGB) és küldi el a
 * csatornánkénti 16 bites ÉRZETI értéket (0 = KI, 65535 = teljes fényerő; a modul számolja át fényre, PWM-re,
 * ditheringgel – D92). A beállítást (D128) a vezérlő minden BOOTED után leküldi, a végén LED_CONFIGURED = 1;
 * addig minden kimenet KI.
 *
 *   RPDO1 (0x200+n)  vezérlő → modul  [csatornák, átmenet, legfeljebb 3 × u16 érték]
 *   TPDO1 (0x180+n)  modul → vezérlő  [6 × csatorna-állapot, modulflagek]  – változáskor
 *   TPDO2 (0x280+n)  modul → vezérlő  [össz-áram mA, sín mV, bemenet mV, hőmérséklet 0,1 °C]  – 5 s / 60 s
 */
#ifndef MP_LED_H
#define MP_LED_H

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

#define MP_HW_TYPE_LED 1u
#define MP_LED_CHANNELS 6u
#define MP_LED_BLOCKS 3u /* [+24 V, CH1, CH2] [+24 V, CH3, CH4] [+24 V, CH5, CH6] – D43 */

/* ---- regiszterek (0x1000–0x1FFF) ---- */
#define MP_REG_LED_CHANNELS 0x1000      /* u8  R   6 */
#define MP_REG_LED_PWM_HZ 0x1001        /* u16 R   25000 */
#define MP_REG_LED_CONFIGURED 0x1002    /* u8  RW  a vezérlő 1-et ír, ha leküldte a beállítást; addig minden KI */
#define MP_REG_LED_CURRENT_LIMIT 0x1010 /* u16 RW  össz-áram korlátja, mA (firmware; ≤ 15000 – D99) */
#define MP_REG_LED_TRIP 0x1011          /* u16 RW  hardveres lekapcsolás küszöbe, mA (COMP2 + DAC – D53) */
#define MP_REG_LED_TRANSITION_MS 0x1012 /* u32 RW  átmenet, ha az RPDO1-ben MP_LED_TRANSITION_REG áll */
#define MP_REG_LED_CH_MAX 0x1020        /* +ch u16 RW  a csatorna árama teljes kitöltésnél, mA (0 = ismeretlen; az
                                           önteszt kitölti, ha 0 – D125) */
#define MP_REG_LED_BLOCK_FUSE 0x1030    /* +blokk u16 RW  a blokkbiztosíték névleges árama, mA (D76, D99) */
#define MP_REG_LED_CH_LEVEL 0x1040      /* +ch u16 R   az aktuális (átmenet közbeni) érzeti érték */
#define MP_REG_LED_CH_STATUS 0x1050     /* +ch u8  R   MP_LED_ST_* */
#define MP_REG_LED_CH_DEADTIME 0x1060   /* +ch u16 RW  holtidő-kalibráció, PWM-lépésben: ennél rövidebb impulzus nem ad
                                           fényt (a kábel ~1,5 µs-os időállandója – D92) */

/* ---- LED-modul saját hibabitjei (MP_REG_ERROR_FLAGS 16–31) ---- */
#define MP_LED_ERR_FET_SHORT (1u << 16) /* egy csatorna FET-je átütött: KI-parancsra is világít */

/* ---- csatorna-állapot (TPDO1 b0–b5, LED_CH_STATUS) ---- */
#define MP_LED_ST_ON (1u << 0)       /* világít (érték > 0) */
#define MP_LED_ST_NO_LOAD (1u << 1)  /* nincs szalag (drain ≈ sín − 2 V kikapcsolva – D65) */
#define MP_LED_ST_FUSE (1u << 2)     /* a blokkbiztosíték kiégett (drain ≈ 0 V kikapcsolva) */
#define MP_LED_ST_FET_SHORT (1u << 3) /* átütött FET (drain mindig ≈ 0 V) */
#define MP_LED_ST_TESTED (1u << 4)   /* az önteszt lefutott (D125) */
#define MP_LED_ST_LIMITED (1u << 5)  /* az áramkorlát miatt halványítva */

/* ---- modulflagek (TPDO1 b6) ---- */
#define MP_LED_F_TRIPPED (1u << 0)    /* hardveres túláram-lekapcsolás volt, minden KI (D129) */
#define MP_LED_F_CONFIGURED (1u << 1) /* megjött a beállítás */

/* ---- az „érzeti érték” jelentése: CIE 1976 L* (a vezérlő ebből számol, a modul ebbe vissza) ----
 * p = érzeti érték 0..1 (= u16 / 65535), y = relatív fény 0..1 */
float mp_led_p_to_light(float p);
float mp_led_light_to_p(float y);
uint16_t mp_led_light_to_u16(float y); /* fény → az RPDO1 érzeti értéke (0 csak y <= 0 esetén) */

/* ---- RPDO1: csatornaértékek ---- */
#define MP_LED_TRANSITION_REG 255u /* az átmenet a LED_TRANSITION_MS regiszterből */
#define MP_LED_TRANSITION_MAX 254u /* 25,4 s, 0,1 s-os lépésben */

typedef struct {
    uint8_t first;      /* első csatorna, 0–5 */
    uint8_t count;      /* 1–3 */
    uint8_t transition; /* 0,1 s-ban (0–254) vagy MP_LED_TRANSITION_REG */
    uint16_t level[3];  /* érzeti érték */
} mp_led_cmd_t;

/* Az RPDO1 adatrésze (len = 2 + 2 × count). false, ha érvénytelen. */
bool mp_led_encode_cmd(const mp_led_cmd_t *c, uint8_t *data, uint8_t *len);
bool mp_led_decode_cmd(const uint8_t *data, uint8_t len, mp_led_cmd_t *c);

/* ---- TPDO1: állapot ---- */
typedef struct {
    uint8_t ch[MP_LED_CHANNELS]; /* MP_LED_ST_* */
    uint8_t flags;               /* MP_LED_F_* */
} mp_led_status_t;

void mp_led_encode_status(const mp_led_status_t *s, uint8_t *data, uint8_t *len);
bool mp_led_decode_status(const uint8_t *data, uint8_t len, mp_led_status_t *s);

/* ---- TPDO2: mérések ---- */
#define MP_LED_MEAS_PERIOD_ON_MS 5000u
#define MP_LED_MEAS_PERIOD_OFF_MS 60000u

typedef struct {
    uint16_t current_ma; /* össz-áram (1 mΩ + INA181) */
    uint16_t rail_mv;    /* a biztosíték utáni +24 V-os sín */
    uint16_t vin_mv;     /* a biztosíték előtti bemenet */
    int16_t temp;        /* 0,1 °C (MCP9701A) */
} mp_led_meas_t;

void mp_led_encode_meas(const mp_led_meas_t *m, uint8_t *data, uint8_t *len);
bool mp_led_decode_meas(const uint8_t *data, uint8_t len, mp_led_meas_t *m);

#ifdef __cplusplus
}
#endif

#endif /* MP_LED_H */
