/*
 * LED-modul – a fényerő-„motor” (hardverfüggetlen; D92, D125, D129, D131, D133).
 *
 * Út a parancstól a PWM-ig:
 *
 *   RPDO1 érzeti érték (u16)  ──átmenet (érzeti skálán, lineárisan)──▶  aktuális érzeti érték
 *       ──CIE L* görbe──▶  fény (0..1)  ──× k (áramkorlát, minden csatornán ugyanaz → a szín nem változik)──▶
 *       ──× (teljes − holtidő) × 256──▶  „hatásos” kitöltés 1/256 lépésben
 *       ──szigma-delta, PWM-periódusonként──▶  egész lépés  ──+ holtidő (ha > 0)──▶  CCR
 *
 * A szigma-delta a hatásos (fényt adó) tartományban ditherel: a legkisebb fényerőn nem „0 és holtidő+1”
 * között vált, hanem néha kiad egy holtidő+1 hosszú impulzust – így a rövid, fel sem futó impulzusok (a kábel
 * ~1,5 µs-os időállandója) nem torzítják a görbét.
 *
 * Hívások:
 *   led_tick()  1 ms-onként (főciklus vagy SysTick): átmenetek, görbe, áramkorlát
 *   led_fill()  a PWM DMA-pufferéhez (pl. a félpuffer-megszakításból): periódusonként 6 CCR-érték
 * A led_tick() a led_fill() számára csak 32 bites szavakat ír (eff_fine) – Cortex-M-en ez atomi.
 */
#ifndef LED_ENGINE_H
#define LED_ENGINE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mp_led.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LED_CH MP_LED_CHANNELS

/* Diagnosztika (D65, D125) – küszöbök; a hardveren kimérendők */
#define LED_DRAIN_ZERO_MV 1500u    /* KI állapotban ennél kisebb drain-feszültség: nincs táp a blokkon / átütött FET */
#define LED_DRAIN_SETTLE_MS 50u    /* ennyi ideig KI legyen a csatorna, mielőtt a drainjét értékeljük */
#define LED_DIAG_MIN_RAIL_MV 8000u /* ez alatt (nincs terhelési táp) nincs drain-diagnosztika */
#define LED_SELFTEST_NO_LOAD_MA 30u /* az önteszt csúcsárama ez alatt: nincs szalag */

typedef struct {
    bool configured;            /* D128: amíg hamis, minden kimenet KI */
    uint16_t current_limit_ma;  /* össz-áram korlátja (0 = nincs) */
    uint16_t ch_max_ma[LED_CH]; /* a csatorna árama teljes kitöltésnél (0 = ismeretlen) */
    uint16_t block_fuse_ma[MP_LED_BLOCKS]; /* a blokkbiztosíték (0 = nincs korlát); RMS-áram ≤ 75 % (D99) */
    uint16_t deadtime[LED_CH];  /* holtidő PWM-lépésben */
    uint32_t long_transition_ms; /* RPDO1 átmenet = 255 esetén */
} led_config_t;

typedef struct {
    led_config_t cfg;
    uint16_t pwm_full; /* a PWM periódusa lépésben (ARR + 1), pl. 80 MHz / 25 kHz = 3200 */

    /* csatornánként */
    float cur[LED_CH];    /* aktuális érzeti érték, 0..1 */
    float start[LED_CH];  /* az átmenet kezdete */
    float target[LED_CH]; /* cél */
    uint32_t t_elapsed[LED_CH], t_total[LED_CH]; /* ms */
    float light[LED_CH];  /* fény a korlát előtt, 0..1 */
    volatile uint32_t eff_fine[LED_CH]; /* hatásos kitöltés × 256 (led_tick írja, led_fill olvassa) */
    uint16_t acc[LED_CH]; /* szigma-delta maradék */
    uint8_t status[LED_CH]; /* MP_LED_ST_* */
    uint32_t off_ms[LED_CH]; /* mióta KI (a drain-diagnosztikához) */
    uint8_t selftest_pending; /* bitmaszk: ezeken a csatornákon kell önteszt (első felkapcsolás – D125) */

    /* áramkorlát */
    float k;    /* az alkalmazott szorzó (0..1) */
    float k_fb; /* a mért áramból (visszacsatolás) */
    float ff_scale; /* az előrecsatolás javítása: mért / becsült áram (a CH_MAX-ok önteszt-csúcsa túlbecsülhet) */
    bool tripped; /* hardveres lekapcsolás volt (D129) */
} led_engine_t;

void led_init(led_engine_t *e, uint16_t pwm_full);

/* RPDO1-parancs. Hardveres lekapcsolás után ez engedélyezi újra a kimeneteket (D129). */
void led_set(led_engine_t *e, const mp_led_cmd_t *c);
/* Egy csatorna közvetlenül (érzeti érték 0..65535, átmenet ms-ban) */
void led_set_channel(led_engine_t *e, uint8_t ch, uint16_t level, uint32_t transition_ms);

void led_tick(led_engine_t *e, uint32_t dt_ms);

/* `periods` PWM-periódus CCR-értékei: ccr[p * LED_CH + ch] */
void led_fill(led_engine_t *e, uint16_t *ccr, size_t periods);

/* Hardveres túláram-lekapcsolás (a break-megszakításból): minden azonnal KI */
void led_trip(led_engine_t *e);

/* Mért össz-áram (szűrve, pl. 100 Hz-cel) – visszacsatolás az áramkorláthoz */
void led_measured_current(led_engine_t *e, uint16_t ma);

/* Drain-feszültségek (D65) – pl. 10 Hz-cel. Kiégett blokkbiztosíték és átütött FET felismerése. */
void led_drain_diag(led_engine_t *e, uint16_t rail_mv, const uint16_t drain_mv[LED_CH]);

/* Önteszt (D125): a hardverréteg a led_selftest_pending maszkban jelzett csatornán az első felfutás közben
 * megméri a csúcsáramot (időzítő-triggerelt ADC, a csatorna impulzusának közepén), és ide adja vissza. */
static inline uint8_t led_selftest_pending(const led_engine_t *e) { return e->selftest_pending; }
void led_selftest_result(led_engine_t *e, uint8_t ch, uint16_t peak_ma);

/* Lekérdezések */
uint16_t led_level(const led_engine_t *e, uint8_t ch); /* aktuális érzeti érték, 0..65535 */
bool led_any_on(const led_engine_t *e);
void led_get_status(const led_engine_t *e, mp_led_status_t *s);
uint16_t led_estimated_current(const led_engine_t *e); /* a CH_MAX-okból, a korlát után, mA */

/* A görbe (exportálva a tesztekhez): érzeti 0..1 → fény 0..1 (CIE 1976 L*) */
float led_perceptual_to_light(float p);

#ifdef __cplusplus
}
#endif

#endif /* LED_ENGINE_H */
