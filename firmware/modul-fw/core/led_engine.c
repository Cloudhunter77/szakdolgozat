/* LED-modul – a fényerő-„motor” (lásd led_engine.h) */
#include "led_engine.h"

#include <string.h>

#define K_MIN 0.02f          /* a visszacsatolás ennél jobban nem halványít (a hardveres védelem úgyis ott van) */
#define K_RECOVER_STEP 0.01f /* a korlát oldása mérésenként (100 Hz-en ~1 s alatt 0 → 1) */
#define K_RECOVER_BELOW 0.97f /* csak akkor old, ha a mért áram a korlát 97 %-a alatt van */
#define FUSE_LOAD 0.75f      /* D99: a biztosíték tartósan a névleges 75 %-áig */
/* Az előrecsatolás önkorrekciója (12-10-i mérés): a CH_MAX-ot az önteszt egy ADC-minta csúcsából veszi, és ha közben más
 * csatorna is ég, annak árama is beleszámít → a becslés nagyobb a valódinál, a korlát túl erősen halványít (1 A helyett
 * 660 mA, rosszabb esetben kialszik). A modul átlagárama viszont pontos (a multiméterrel egyezik), ezért a becslést a
 * mért / becsült aránnyal skálázzuk, aluláteresztővel. */
#define FF_MIN_EST_MA 100.0f /* ennél kisebb becslésnél az arány zajos: nem frissít */
#define FF_GAIN 0.25f        /* mérésenként (100 Hz) – kb. 40 ms-os időállandó */
#define FF_SCALE_MIN 0.1f
#define FF_SCALE_MAX 4.0f

float led_perceptual_to_light(float p) { return mp_led_p_to_light(p); }

void led_init(led_engine_t *e, uint16_t pwm_full)
{
    memset(e, 0, sizeof(*e));
    e->pwm_full = pwm_full;
    e->k = 1.0f;
    e->k_fb = 1.0f;
    e->ff_scale = 1.0f;
}

void led_set_channel(led_engine_t *e, uint8_t ch, uint16_t level, uint32_t transition_ms)
{
    if (ch >= LED_CH) {
        return;
    }
    float t = (float)level / 65535.0f;
    if (level > 0 && e->target[ch] <= 0.0f && e->cur[ch] <= 0.0f && !(e->status[ch] & MP_LED_ST_TESTED)) {
        e->selftest_pending |= (uint8_t)(1u << ch); /* első felkapcsolás → önteszt (D125) */
    }
    e->start[ch] = e->cur[ch];
    e->target[ch] = t;
    e->t_elapsed[ch] = 0;
    e->t_total[ch] = transition_ms;
    if (transition_ms == 0) {
        e->cur[ch] = t;
    }
}

void led_set(led_engine_t *e, const mp_led_cmd_t *c)
{
    if (c->count < 1 || c->count > 3 || (unsigned)c->first + c->count > LED_CH) {
        return;
    }
    uint32_t ms = c->transition == MP_LED_TRANSITION_REG ? e->cfg.long_transition_ms : 100u * c->transition;
    if (e->tripped) {
        /* D129: új parancs engedélyezi újra; a többi csatorna 0-ról indul (a lekapcsolás mindent nullázott) */
        e->tripped = false;
        e->k_fb = 1.0f;
    }
    for (uint8_t i = 0; i < c->count; i++) {
        led_set_channel(e, (uint8_t)(c->first + i), c->level[i], ms);
    }
}

static float compute_k(led_engine_t *e)
{
    float k = e->k_fb;
    /* előrecsatolás a CH_MAX-okból: az össz-áram átlaga (a főbiztosíték a pufferkondenzátorok előtt van) */
    float total = 0.0f;
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        total += e->light[ch] * (float)e->cfg.ch_max_ma[ch];
    }
    total *= e->ff_scale;
    if (e->cfg.current_limit_ma && total > (float)e->cfg.current_limit_ma) {
        float kk = (float)e->cfg.current_limit_ma / total;
        if (kk < k) k = kk;
    }
    /* A blokkbiztosítékon a szaggatott áram folyik, és az effektív értéke melegíti: I_RMS² = I1²·D1 + I2²·D2 + 2·I1·I2·D12,
     * ahol D12 a két impulzus átlapolódása – a legrosszabb esettel (min(D1, D2)) számolva, a fázisoktól függetlenül.
     * I_RMS² a kitöltéssel arányos, ezért a szorzó a négyzetek aránya. */
    for (uint8_t b = 0; b < MP_LED_BLOCKS; b++) {
        if (!e->cfg.block_fuse_ma[b]) continue;
        float i1 = (float)e->cfg.ch_max_ma[2u * b], i2 = (float)e->cfg.ch_max_ma[2u * b + 1u];
        float d1 = e->light[2u * b], d2 = e->light[2u * b + 1u];
        float rms2 = (i1 * i1 * d1 + i2 * i2 * d2 + 2.0f * i1 * i2 * (d1 < d2 ? d1 : d2)) * e->ff_scale * e->ff_scale;
        float lim = FUSE_LOAD * (float)e->cfg.block_fuse_ma[b];
        if (rms2 > lim * lim) {
            float kk = lim * lim / rms2;
            if (kk < k) k = kk;
        }
    }
    return k;
}

void led_tick(led_engine_t *e, uint32_t dt_ms)
{
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        if (e->t_elapsed[ch] < e->t_total[ch]) {
            e->t_elapsed[ch] += dt_ms;
            if (e->t_elapsed[ch] >= e->t_total[ch]) {
                e->cur[ch] = e->target[ch];
            } else {
                float f = (float)e->t_elapsed[ch] / (float)e->t_total[ch];
                e->cur[ch] = e->start[ch] + (e->target[ch] - e->start[ch]) * f;
            }
        } else {
            e->cur[ch] = e->target[ch];
        }
        e->light[ch] = led_perceptual_to_light(e->cur[ch]);
    }

    e->k = compute_k(e);
    bool off = !e->cfg.configured || e->tripped;

    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        uint32_t span = e->pwm_full > e->cfg.deadtime[ch] ? (uint32_t)(e->pwm_full - e->cfg.deadtime[ch]) : 0u;
        uint32_t v = 0;
        if (!off && e->light[ch] > 0.0f) {
            float x = e->light[ch] * e->k * (float)span * 256.0f + 0.5f;
            v = x >= (float)(span * 256u) ? span * 256u : (uint32_t)x;
            if (v == 0) {
                v = 1; /* a legkisebb nem nulla érték se tűnjön el */
            }
        }
        e->eff_fine[ch] = v;

        uint8_t st = e->status[ch] & (uint8_t)~(MP_LED_ST_ON | MP_LED_ST_LIMITED);
        if (v) {
            st |= MP_LED_ST_ON;
            if (e->k < 0.999f) st |= MP_LED_ST_LIMITED;
            e->off_ms[ch] = 0;
        } else if (e->off_ms[ch] < 0x7FFFFFFFu) {
            e->off_ms[ch] += dt_ms;
        }
        e->status[ch] = st;
    }
}

void led_fill(led_engine_t *e, uint16_t *ccr, size_t periods)
{
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        uint32_t v = e->eff_fine[ch];
        uint32_t whole = v >> 8;
        uint32_t frac = v & 0xFFu;
        uint32_t dead = e->cfg.deadtime[ch];
        uint16_t acc = e->acc[ch];
        for (size_t p = 0; p < periods; p++) {
            uint32_t n = whole;
            acc = (uint16_t)(acc + frac);
            if (acc >= 256u) {
                acc = (uint16_t)(acc - 256u);
                n++;
            }
            uint32_t c = n ? n + dead : 0u;
            if (c > e->pwm_full) c = e->pwm_full;
            ccr[p * LED_CH + ch] = (uint16_t)c;
        }
        e->acc[ch] = v ? acc : 0;
    }
}

void led_trip(led_engine_t *e)
{
    e->tripped = true;
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        e->cur[ch] = e->start[ch] = e->target[ch] = 0.0f;
        e->t_elapsed[ch] = e->t_total[ch] = 0;
        e->light[ch] = 0.0f;
        e->eff_fine[ch] = 0;
        e->status[ch] &= (uint8_t)~(MP_LED_ST_ON | MP_LED_ST_LIMITED);
    }
}

/* a CH_MAX-okból becsült áram az alkalmazott k mellett, a javítás nélkül */
static float estimate_raw(const led_engine_t *e)
{
    float total = 0.0f;
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        if (e->eff_fine[ch]) total += e->light[ch] * e->k * (float)e->cfg.ch_max_ma[ch];
    }
    return total;
}

void led_measured_current(led_engine_t *e, uint16_t ma)
{
    float est = estimate_raw(e);
    if (est >= FF_MIN_EST_MA) {
        float r = (float)ma / est;
        e->ff_scale += FF_GAIN * (r - e->ff_scale);
        if (e->ff_scale < FF_SCALE_MIN) e->ff_scale = FF_SCALE_MIN;
        if (e->ff_scale > FF_SCALE_MAX) e->ff_scale = FF_SCALE_MAX;
    }
    uint16_t lim = e->cfg.current_limit_ma;
    if (!lim) {
        e->k_fb = 1.0f;
        return;
    }
    if (ma > lim) {
        /* az alkalmazott k mellett ennyi folyt → ennyivel kell lejjebb venni */
        float k = e->k * (float)lim / (float)ma;
        e->k_fb = k < K_MIN ? K_MIN : k;
    } else if ((float)ma < K_RECOVER_BELOW * (float)lim && e->k_fb < 1.0f) {
        e->k_fb += K_RECOVER_STEP;
        if (e->k_fb > 1.0f) e->k_fb = 1.0f;
    }
}

void led_drain_diag(led_engine_t *e, uint16_t rail_mv, const uint16_t drain_mv[LED_CH])
{
    if (rail_mv < LED_DIAG_MIN_RAIL_MV) {
        return; /* nincs terhelési táp: ezt a VIN-mérés jelzi, nem a csatorna */
    }
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        if (e->off_ms[ch] < LED_DRAIN_SETTLE_MS) {
            continue; /* csak KI állapotban, beállás után értékelhető */
        }
        uint8_t other = ch ^ 1u; /* a blokk másik csatornája */
        uint8_t st = e->status[ch];
        if (drain_mv[ch] >= LED_DRAIN_ZERO_MV) {
            st &= (uint8_t)~(MP_LED_ST_FUSE | MP_LED_ST_FET_SHORT);
        } else {
            /* KI, mégis ~0 V: vagy nincs táp a blokkon (biztosíték), vagy a FET zárlatos.
             * Ha a blokk másik csatornáján van feszültség, a táp megvan → FET. */
            bool other_off = e->off_ms[other] >= LED_DRAIN_SETTLE_MS;
            bool other_low_duty = e->light[other] * e->k < 0.5f;
            if (drain_mv[other] >= LED_DRAIN_ZERO_MV && (other_off || other_low_duty)) {
                st = (uint8_t)((st & ~MP_LED_ST_FUSE) | MP_LED_ST_FET_SHORT);
            } else if (other_off && drain_mv[other] < LED_DRAIN_ZERO_MV) {
                st = (uint8_t)((st & ~MP_LED_ST_FET_SHORT) | MP_LED_ST_FUSE);
            }
            /* különben (a másik világít, nagy kitöltéssel): nem dönthető el, marad a régi */
        }
        e->status[ch] = st;
    }
}

void led_selftest_result(led_engine_t *e, uint8_t ch, uint16_t peak_ma)
{
    if (ch >= LED_CH) {
        return;
    }
    e->selftest_pending &= (uint8_t)~(1u << ch);
    uint8_t st = (uint8_t)(e->status[ch] | MP_LED_ST_TESTED);
    if (peak_ma < LED_SELFTEST_NO_LOAD_MA) {
        st |= MP_LED_ST_NO_LOAD;
    } else {
        st &= (uint8_t)~MP_LED_ST_NO_LOAD;
        if (e->cfg.ch_max_ma[ch] == 0) {
            e->cfg.ch_max_ma[ch] = peak_ma; /* a csúcsáram = a teljes kitöltésnél folyó áram */
        }
    }
    e->status[ch] = st;
}

uint16_t led_level(const led_engine_t *e, uint8_t ch)
{
    if (ch >= LED_CH) return 0;
    float x = e->cur[ch] * 65535.0f + 0.5f;
    return x >= 65535.0f ? 65535u : (uint16_t)x;
}

bool led_any_on(const led_engine_t *e)
{
    for (uint8_t ch = 0; ch < LED_CH; ch++) {
        if (e->eff_fine[ch]) return true;
    }
    return false;
}

void led_get_status(const led_engine_t *e, mp_led_status_t *s)
{
    memcpy(s->ch, e->status, LED_CH);
    s->flags = (uint8_t)((e->tripped ? MP_LED_F_TRIPPED : 0u) | (e->cfg.configured ? MP_LED_F_CONFIGURED : 0u));
}

uint16_t led_estimated_current(const led_engine_t *e)
{
    float total = estimate_raw(e) * e->ff_scale;
    return total >= 65535.0f ? 65535u : (uint16_t)(total + 0.5f);
}
