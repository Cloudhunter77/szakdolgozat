/*
 * Vezérlő – a LED-modul beállítása (D128) szöveges formában. Ugyanez a szöveg kerül az NVS-be (kulcs: a modul
 * UID32-je), és ezt írja be a felhasználó (pl. soros konzolon) vagy adja meg fixen a bemutató firmware-e.
 *
 *   rgb:1-3  cct:5-6@3000/6000  mono:4  limit:9000  trip:16000  max:4000  max:4=2500  fuse:3=4000  dead:120
 *
 * A csatornák számozása a NYÁK feliratai szerint 1–6 (CH1–CH6), a blokkoké 1–3.
 *   mono:N               egyszínű szalag az N. csatornán
 *   cct:N-M[@W/C]        CCT szalag (M = N + 1, egy blokkon belül: 1-2, 3-4, 5-6); N = meleg (W K), M = hideg (C K)
 *   rgb:N-M              RGB szalag (M = N + 2), R = N, G = N + 1, B = N + 2
 *   cctc:…               mint a cct, de állandó összfénnyel (nem a D16 szerinti max. fényerővel)
 *   limit:mA trip:mA     össz-áram korlátja / a hardveres lekapcsolás küszöbe
 *   max:mA | max:N=mA    a csatorna árama teljes kitöltésnél (mind / az N.)
 *   fuse:mA | fuse:B=mA  a blokkbiztosíték (mind / a B. blokk)
 *   dead:v | dead:N=v    holtidő PWM-lépésben
 */
#ifndef VZ_CONFIG_H
#define VZ_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#include "mp_input.h"
#include "mp_relay.h"
#include "vz_color.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VZ_MAX_GROUPS 6

typedef struct {
    uint8_t ngroups;
    vz_group_t groups[VZ_MAX_GROUPS]; /* a Matter-endpointok sorrendje is ez */
    uint16_t current_limit_ma;        /* 0 = a modul alapértéke */
    uint16_t trip_ma;                 /* 0 = a modul alapértéke */
    uint16_t ch_max_ma[6];
    uint16_t block_fuse_ma[3];
    uint16_t deadtime[6];
} vz_led_cfg_t;

/* Szövegből. 0 = rendben; különben -1, és az err-be a hiba (magyarul). */
int vz_led_cfg_parse(const char *text, vz_led_cfg_t *cfg, char *err, size_t errlen);

/* Szövegbe (kanonikus alak, visszaolvasható). Visszatérés: a hossz, vagy -1, ha nem fér el. */
int vz_led_cfg_format(const vz_led_cfg_t *cfg, char *buf, size_t len);

/*
 * Relémodul (JAVASLAT):  pair:1-2  max:1=35000  max:2=35000  dead:500
 *   pair:N-M       reteszelt pár (1-2 vagy 3-4) – a kettő soha nincs egyszerre BE
 *   max:ms | max:K=ms   leghosszabb BE-idő (mind / a K. relé; K = 1–4, a NYÁK-on K1–K4)
 *   dead:ms        holtidő irányváltáskor (50–10000)
 */
typedef struct {
    uint8_t interlock;     /* bit0: K1–K2, bit1: K3–K4 */
    uint16_t deadtime_ms;  /* 0 = a modul alapértéke */
    uint32_t max_on_ms[MP_RELAY_COUNT];
} vz_relay_cfg_t;

/*
 * Bemeneti modul (JAVASLAT):  btn:0 door:1 pir:2 switch:3 analog:4@100 inv:1 deb:1=50 env:60
 *   btn:N      nyomógomb (rövid / dupla / hosszú nyomás → Matter Generic Switch)
 *   switch:N   kapcsoló (BE/KI)        door:N   ajtó-/ablakérzékelő (Matter Contact Sensor)
 *   pir:N      mozgásérzékelő (Matter Occupancy Sensor)
 *   analog:N[@mV]  analóg bemenet (ennyi változásnál küld)     a fel nem sorolt bemenetek KI
 *   inv:N      az alapértelmezett logika megfordítása. Alapból a gomb, a kapcsoló és az ajtó GND-re zár (a modulon
 *              10 k felhúzás): LOW = lenyomva / BE / csukva (Hall AH1911: mágnesnél LOW); a pir alapból HIGH = mozgás      deb:ms | deb:N=ms   pergésmentesítés
 *   env:s      a HDC3020 mérésének küldése (0 = soha)
 * A bemenetek számozása a NYÁK feliratai szerint IN0–IN6.
 */
typedef enum { VZ_IN_OFF = 0, VZ_IN_BUTTON, VZ_IN_SWITCH, VZ_IN_CONTACT, VZ_IN_MOTION, VZ_IN_ANALOG } vz_in_type_t;

typedef struct {
    uint8_t type[MP_INPUT_COUNT]; /* vz_in_type_t */
    uint8_t invert;
    uint16_t debounce_ms[MP_INPUT_COUNT]; /* 0 = a modul alapértéke */
    uint16_t analog_delta[MP_INPUT_COUNT];
    uint16_t env_period_s;                /* 0 = a modul alapértéke */
    bool env_set;
} vz_input_cfg_t;

int vz_relay_cfg_parse(const char *text, vz_relay_cfg_t *cfg, char *err, size_t errlen);
int vz_relay_cfg_format(const vz_relay_cfg_t *cfg, char *buf, size_t len);
/* A modulnak írt invertálás: az alapértelmezés (btn, switch, door: LOW = aktív) XOR az inv:N-ek */
uint8_t vz_input_invert_mask(const vz_input_cfg_t *cfg);
int vz_input_cfg_parse(const char *text, vz_input_cfg_t *cfg, char *err, size_t errlen);
int vz_input_cfg_format(const vz_input_cfg_t *cfg, char *buf, size_t len);

/* Bármelyik modultípus (a HW_TYPE szerint) */
typedef struct {
    uint8_t hw_type;
    union {
        vz_led_cfg_t led;
        vz_relay_cfg_t relay;
        vz_input_cfg_t input;
    } u;
} vz_cfg_t;

int vz_cfg_parse(uint8_t hw_type, const char *text, vz_cfg_t *cfg, char *err, size_t errlen);
int vz_cfg_format(const vz_cfg_t *cfg, char *buf, size_t len);

#ifdef __cplusplus
}
#endif

#endif /* VZ_CONFIG_H */
