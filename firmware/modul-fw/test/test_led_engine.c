/*
 * LED-motor – egységtesztek Linuxon (make test).
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "led_engine.h"
#include "test.h"

#define FULL 3200u /* 80 MHz / 25 kHz */

static led_engine_t eng;

static void setup(void)
{
    led_init(&eng, FULL);
    eng.cfg.configured = true;
}

/* N periódus átlagos „hatásos” kitöltése egy csatornán (a holtidő nélkül) */
static double avg_effective(uint8_t ch, size_t periods)
{
    static uint16_t buf[25600 * LED_CH];
    led_fill(&eng, buf, periods);
    double sum = 0;
    for (size_t p = 0; p < periods; p++) {
        uint16_t c = buf[p * LED_CH + ch];
        if (c) sum += (double)(c - eng.cfg.deadtime[ch]);
    }
    return sum / (double)periods;
}

static void test_curve(void)
{
    printf("Érzeti görbe (CIE L*)\n");
    CHECK(led_perceptual_to_light(0.0f) == 0.0f);
    CHECK(led_perceptual_to_light(1.0f) == 1.0f);
    CHECK(fabsf(led_perceptual_to_light(0.5f) - 0.1842f) < 0.001f); /* L* = 50 → Y ≈ 18,4 % */
    /* folytonos az L* = 8 töréspontnál */
    CHECK(fabsf(led_perceptual_to_light(0.0799f) - led_perceptual_to_light(0.0801f)) < 0.0001f);
    /* szigorúan monoton mind a 65536 kódra */
    float prev = -1.0f;
    int bad = 0;
    for (uint32_t i = 0; i <= 65535; i++) {
        float y = led_perceptual_to_light((float)i / 65535.0f);
        if (!(y > prev)) bad++;
        prev = y;
    }
    CHECK(bad == 0);
}

static void test_transition(void)
{
    printf("Átmenet az érzeti skálán\n");
    setup();
    led_set_channel(&eng, 0, 65535, 1000);
    for (int i = 0; i < 500; i++) led_tick(&eng, 1);
    CHECK(abs((int)led_level(&eng, 0) - 32768) < 100);
    for (int i = 0; i < 500; i++) led_tick(&eng, 1);
    CHECK(led_level(&eng, 0) == 65535);

    /* átmenet közben új cél: az aktuális értékről indul, nem ugrik */
    led_set_channel(&eng, 0, 0, 1000);
    for (int i = 0; i < 250; i++) led_tick(&eng, 1);
    uint16_t mid = led_level(&eng, 0);
    CHECK(abs((int)mid - 49152) < 100);
    led_set_channel(&eng, 0, 65535, 1000);
    led_tick(&eng, 1);
    CHECK(abs((int)led_level(&eng, 0) - (int)mid) < 100);

    /* 0 ms = azonnal */
    led_set_channel(&eng, 1, 20000, 0);
    led_tick(&eng, 1);
    CHECK(led_level(&eng, 1) == 20000);

    /* RPDO1-parancs: 0,1 s-os egység és a 255 = regiszter */
    eng.cfg.long_transition_ms = 30000;
    mp_led_cmd_t c = {.first = 3, .count = 2, .transition = 10, .level = {65535, 65535}};
    led_set(&eng, &c);
    CHECK(eng.t_total[3] == 1000 && eng.t_total[4] == 1000);
    c.transition = MP_LED_TRANSITION_REG;
    led_set(&eng, &c);
    CHECK(eng.t_total[3] == 30000);
}

static void test_dither(void)
{
    printf("Szigma-delta: az átlag pontos, a legkisebb fényerő is megvan\n");
    setup();
    const uint16_t levels[] = {1, 10, 100, 1000, 5000, 20000, 40000, 65000, 65535};
    int bad = 0;
    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); i++) {
        led_set_channel(&eng, 0, levels[i], 0);
        led_tick(&eng, 1);
        double expect = (double)eng.eff_fine[0] / 256.0;
        double got = avg_effective(0, 25600);
        if (fabs(got - expect) > 0.01) {
            bad++;
            printf("  szint %u: várt %.4f, kapott %.4f\n", levels[i], expect, got);
        }
    }
    CHECK(bad == 0);

    uint16_t buf[100 * LED_CH];
    led_set_channel(&eng, 0, 65535, 0);
    led_set_channel(&eng, 1, 0, 0);
    led_tick(&eng, 1);
    led_fill(&eng, buf, 100);
    int full = 0, zero = 0;
    for (int p = 0; p < 100; p++) {
        full += buf[p * LED_CH + 0] == FULL;
        zero += buf[p * LED_CH + 1] == 0;
    }
    CHECK(full == 100 && zero == 100);

    /* a legkisebb nem nulla kód sem tűnik el */
    led_set_channel(&eng, 0, 1, 0);
    led_tick(&eng, 1);
    CHECK(eng.eff_fine[0] >= 1);
}

static void test_deadtime(void)
{
    printf("Holtidő: kis fényerőn ritka, de elég hosszú impulzusok\n");
    setup();
    eng.cfg.deadtime[2] = 120; /* ~1,5 µs 80 MHz-en */
    led_set_channel(&eng, 2, 2000, 0);
    led_tick(&eng, 1);
    uint16_t buf[3200 * LED_CH];
    led_fill(&eng, buf, 3200);
    int shortp = 0, pulses = 0;
    for (int p = 0; p < 3200; p++) {
        uint16_t c = buf[p * LED_CH + 2];
        if (c) {
            pulses++;
            if (c <= 120) shortp++;
        }
    }
    CHECK(pulses > 0 && shortp == 0);
    /* teljes fényerő holtidővel is 100 % */
    led_set_channel(&eng, 2, 65535, 0);
    led_tick(&eng, 1);
    led_fill(&eng, buf, 10);
    CHECK(buf[2] == FULL && buf[LED_CH * 9 + 2] == FULL);
}

static void test_not_configured(void)
{
    printf("Beállítás nélkül minden KI (D128)\n");
    led_init(&eng, FULL);
    led_set_channel(&eng, 0, 65535, 0);
    led_tick(&eng, 1);
    CHECK(eng.eff_fine[0] == 0 && !led_any_on(&eng));
    eng.cfg.configured = true;
    led_tick(&eng, 1);
    CHECK(eng.eff_fine[0] > 0 && led_any_on(&eng));
}

static void test_limit(void)
{
    printf("Áramkorlát: előrecsatolás, biztosíték, visszacsatolás; a szín nem változik\n");
    setup();
    for (int ch = 0; ch < (int)LED_CH; ch++) eng.cfg.ch_max_ma[ch] = 3000;
    eng.cfg.current_limit_ma = 9000;
    for (int ch = 0; ch < (int)LED_CH; ch++) led_set_channel(&eng, (uint8_t)ch, 65535, 0);
    led_tick(&eng, 1);
    CHECK(fabsf(eng.k - 0.5f) < 0.001f);
    CHECK(abs((int)led_estimated_current(&eng) - 9000) < 5);
    CHECK(eng.status[0] & MP_LED_ST_LIMITED);

    /* arány: ch1 a ch0 fényének negyede marad */
    setup();
    for (int ch = 0; ch < (int)LED_CH; ch++) eng.cfg.ch_max_ma[ch] = 5000;
    eng.cfg.current_limit_ma = 3000;
    led_set_channel(&eng, 0, 65535, 0);
    float p_quarter = 0.0f; /* az érzeti érték, ahol a fény 25 % */
    for (int i = 0; i <= 65535; i++) {
        if (led_perceptual_to_light((float)i / 65535.0f) >= 0.25f) { p_quarter = (float)i; break; }
    }
    led_set_channel(&eng, 1, (uint16_t)p_quarter, 0);
    led_tick(&eng, 1);
    CHECK(eng.k < 0.49f);
    double ratio = (double)eng.eff_fine[1] / (double)eng.eff_fine[0];
    CHECK(fabs(ratio - 0.25) < 0.002);

    /* blokkbiztosíték: 4 A → 3 A tartósan (75 %, D99); a 0. blokk két csatornája 2 × 3 A lenne */
    setup();
    for (int ch = 0; ch < (int)LED_CH; ch++) eng.cfg.ch_max_ma[ch] = 3000;
    eng.cfg.block_fuse_ma[0] = 4000;
    led_set_channel(&eng, 0, 65535, 0);
    led_set_channel(&eng, 1, 65535, 0);
    led_set_channel(&eng, 2, 65535, 0); /* a 1. blokk nem korlátoz */
    led_tick(&eng, 1);
    CHECK(fabsf(eng.k - 0.25f) < 0.001f); /* RMS: 6 A · √0,25 = 3 A */

    /* egy 10 A-es szalag 10 A-es biztosítékon: legfeljebb 56 % kitöltés (10 A · √0,5625 = 7,5 A) */
    setup();
    eng.cfg.ch_max_ma[0] = 10000;
    eng.cfg.block_fuse_ma[0] = 10000;
    led_set_channel(&eng, 0, 65535, 0);
    led_tick(&eng, 1);
    CHECK(fabsf(eng.k - 0.5625f) < 0.001f);

    /* a szabályosan választott biztosíték (4,2 A-es szalag, 6,3 A – D145) sosem korlátoz */
    setup();
    eng.cfg.ch_max_ma[0] = 4200;
    eng.cfg.block_fuse_ma[0] = 6300;
    led_set_channel(&eng, 0, 65535, 0);
    led_tick(&eng, 1);
    CHECK(eng.k == 1.0f);

    /* bármilyen kitöltéspárnál a legrosszabb átlapolódással számolt RMS-áram a 75 % alatt marad */
    for (int a = 0; a <= 65535; a += 4369) {
        for (int c = 0; c <= 65535; c += 4369) {
            setup();
            eng.cfg.ch_max_ma[0] = 8000;
            eng.cfg.ch_max_ma[1] = 5000;
            eng.cfg.block_fuse_ma[0] = 10000;
            led_set_channel(&eng, 0, (uint16_t)a, 0);
            led_set_channel(&eng, 1, (uint16_t)c, 0);
            led_tick(&eng, 1);
            double d1 = eng.light[0] * eng.k, d2 = eng.light[1] * eng.k;
            double both = d1 < d2 ? d1 : d2;
            /* időben: both ideig 13 A, a maradékban csak az egyik csatorna */
            double rms = sqrt(both * 13.0 * 13.0 + (d1 - both) * 64.0 + (d2 - both) * 25.0);
            CHECK(rms <= 7.5 + 0.001);
        }
    }

    /* visszacsatolás: CH_MAX nélkül a mért áramból */
    setup();
    eng.cfg.current_limit_ma = 10000;
    led_set_channel(&eng, 0, 65535, 0);
    led_tick(&eng, 1);
    CHECK(eng.k == 1.0f);
    led_measured_current(&eng, 12500);
    led_tick(&eng, 1);
    CHECK(fabsf(eng.k - 0.8f) < 0.001f);
    led_measured_current(&eng, 10000); /* pont a korláton: marad */
    led_tick(&eng, 1);
    CHECK(fabsf(eng.k - 0.8f) < 0.001f);
    /* a felhasználó lejjebb veszi: a korlát fokozatosan old */
    for (int i = 0; i < 30; i++) {
        led_measured_current(&eng, 5000);
        led_tick(&eng, 1);
    }
    CHECK(eng.k == 1.0f);
    CHECK(!(eng.status[0] & MP_LED_ST_LIMITED));
}

/* A 12-10-i mérés: a CH_MAX-ok (önteszt-csúcs) túlbecsülnek; a szalag valódi árama ennél kisebb. A mért átlagáram
 * a pontos – a korlátnak arra kell beállnia, nem a becslés alá. */
static float plant_ma(const float real_max[LED_CH])
{
    float ma = 0.0f;
    for (int ch = 0; ch < (int)LED_CH; ch++) ma += eng.light[ch] * eng.k * real_max[ch];
    return ma;
}

static void run_overestimate(float factor)
{
    /* RGB (CH1–3) 900 mA + CCT (CH5–6) 840 mA teljes fényen = 1,74 A; korlát 1 A */
    const float real_max[LED_CH] = {300, 300, 300, 0, 420, 420};
    setup();
    for (int ch = 0; ch < (int)LED_CH; ch++) eng.cfg.ch_max_ma[ch] = (uint16_t)(real_max[ch] * factor);
    eng.cfg.current_limit_ma = 1000;
    for (int ch = 0; ch < (int)LED_CH; ch++)
        if (real_max[ch] > 0) led_set_channel(&eng, (uint8_t)ch, 65535, 0);
    led_tick(&eng, 1);
    float meas = plant_ma(real_max); /* a mérés egy körrel késik (10 ms-os ablak) */
    float lo = 1e9f, hi = 0.0f;
    for (int i = 0; i < 300; i++) { /* 3 s, 100 Hz */
        led_measured_current(&eng, (uint16_t)(meas + 0.5f));
        led_tick(&eng, 10);
        meas = plant_ma(real_max);
        if (i >= 200) {
            if (meas < lo) lo = meas;
            if (meas > hi) hi = meas;
        }
    }
    CHECK(lo > 940.0f && hi < 1030.0f); /* 1 A körül áll be: nem alszik ki, nem halványít túl */
}

static void test_limit_overestimate(void)
{
    printf("Áramkorlát túlbecsült CH_MAX-okkal (12-10-i mérés): a mért áram javítja az előrecsatolást\n");
    run_overestimate(1.0f);
    run_overestimate(1.5f); /* a 12-10-i eset: 660 mA helyett 1 A */
    run_overestimate(5.0f); /* a j105-ös kialvás */
    run_overestimate(0.5f); /* alulbecslés: a visszacsatolás fogja meg */
}

static void test_trip(void)
{
    printf("Hardveres lekapcsolás: minden KI, új parancsig (D129)\n");
    setup();
    led_set_channel(&eng, 0, 65535, 0);
    led_set_channel(&eng, 5, 30000, 0);
    led_tick(&eng, 1);
    led_trip(&eng);
    CHECK(!led_any_on(&eng));
    for (int i = 0; i < 100; i++) led_tick(&eng, 1);
    CHECK(!led_any_on(&eng) && led_level(&eng, 0) == 0);
    mp_led_status_t s;
    led_get_status(&eng, &s);
    CHECK(s.flags & MP_LED_F_TRIPPED);

    mp_led_cmd_t c = {.first = 0, .count = 1, .transition = 0, .level = {40000}};
    led_set(&eng, &c);
    led_tick(&eng, 1);
    CHECK(led_any_on(&eng) && !eng.tripped);
    CHECK(led_level(&eng, 5) == 0); /* a többi nem kapcsol vissza magától */
}

static void settle_off(void)
{
    for (int i = 0; i < (int)LED_DRAIN_SETTLE_MS + 5; i++) led_tick(&eng, 1);
}

static void test_drain_diag(void)
{
    printf("Drain-diagnosztika: kiégett blokkbiztosíték, átütött FET (D65)\n");
    setup();
    settle_off();
    uint16_t d[LED_CH] = {21500, 21500, 21500, 21500, 21500, 21500};
    led_drain_diag(&eng, 24000, d);
    for (int ch = 0; ch < (int)LED_CH; ch++) CHECK(!(eng.status[ch] & (MP_LED_ST_FUSE | MP_LED_ST_FET_SHORT)));

    /* 1. blokk (CH3–4) mindkét drainje 0 → biztosíték */
    d[2] = 50;
    d[3] = 40;
    /* CH5 (0-tól: 4) zárlatos FET, a párja (5) rendben */
    d[4] = 20;
    led_drain_diag(&eng, 24000, d);
    CHECK((eng.status[2] & MP_LED_ST_FUSE) && (eng.status[3] & MP_LED_ST_FUSE));
    CHECK((eng.status[4] & MP_LED_ST_FET_SHORT) && !(eng.status[4] & MP_LED_ST_FUSE));
    CHECK(!(eng.status[5] & (MP_LED_ST_FUSE | MP_LED_ST_FET_SHORT)));

    /* nincs terhelési táp: nem változtat */
    uint16_t zero[LED_CH] = {0};
    led_drain_diag(&eng, 3000, zero);
    CHECK(!(eng.status[0] & MP_LED_ST_FUSE));

    /* a biztosítékot kicserélték */
    d[2] = d[3] = 21500;
    d[4] = 21500;
    led_drain_diag(&eng, 24000, d);
    CHECK(!(eng.status[2] & MP_LED_ST_FUSE) && !(eng.status[4] & MP_LED_ST_FET_SHORT));

    /* bekapcsolt csatornát nem értékel */
    led_set_channel(&eng, 0, 65535, 0);
    led_tick(&eng, 1);
    d[0] = 100;
    led_drain_diag(&eng, 24000, d);
    CHECK(!(eng.status[0] & (MP_LED_ST_FUSE | MP_LED_ST_FET_SHORT)));
}

static void test_selftest(void)
{
    printf("Önteszt az első felkapcsoláskor (D125)\n");
    setup();
    CHECK(led_selftest_pending(&eng) == 0);
    led_set_channel(&eng, 0, 30000, 500);
    led_set_channel(&eng, 1, 30000, 500);
    CHECK(led_selftest_pending(&eng) == 0x03);
    led_selftest_result(&eng, 0, 2400);
    led_selftest_result(&eng, 1, 5);
    CHECK(led_selftest_pending(&eng) == 0);
    CHECK((eng.status[0] & MP_LED_ST_TESTED) && !(eng.status[0] & MP_LED_ST_NO_LOAD));
    CHECK(eng.cfg.ch_max_ma[0] == 2400); /* megtanulta */
    CHECK((eng.status[1] & MP_LED_ST_TESTED) && (eng.status[1] & MP_LED_ST_NO_LOAD));
    /* második felkapcsolás: nincs új teszt */
    led_set_channel(&eng, 0, 0, 0);
    led_tick(&eng, 1);
    led_set_channel(&eng, 0, 30000, 0);
    CHECK(led_selftest_pending(&eng) == 0);
    /* a megadott CH_MAX-ot nem írja felül */
    eng.cfg.ch_max_ma[2] = 4000;
    led_set_channel(&eng, 2, 100, 0);
    led_selftest_result(&eng, 2, 3900);
    CHECK(eng.cfg.ch_max_ma[2] == 4000);
}

static void test_low_end_report(void)
{
    printf("Kis fényerő – mérőszámok (a dolgozathoz)\n");
    setup();
    eng.cfg.deadtime[0] = 120;
    /* az érzeti kódok közti legnagyobb relatív fénylépcső 1 % fényerő felett */
    double worst = 0.0;
    uint32_t prev = 0, distinct = 0;
    for (uint32_t p = 1; p <= 65535; p++) {
        led_set_channel(&eng, 0, (uint16_t)p, 0);
        led_tick(&eng, 1);
        uint32_t v = eng.eff_fine[0];
        if (v != prev) distinct++;
        double y = led_perceptual_to_light((float)p / 65535.0f);
        if (y >= 0.01 && prev) {
            double step = ((double)v - (double)prev) / (double)prev;
            if (step > worst) worst = step;
        }
        prev = v;
    }
    led_set_channel(&eng, 0, 1, 0);
    led_tick(&eng, 1);
    printf("  különböző kimeneti szintek: %u (a 65535 kódból)\n", distinct);
    printf("  legnagyobb lépcső 1 %% fényerő felett: %.4f %%\n", 100.0 * worst);
    printf("  legkisebb fényerő: %.6f %% (%.4f PWM-lépés átlagosan)\n",
           100.0 * (double)eng.eff_fine[0] / 256.0 / (FULL - 120), (double)eng.eff_fine[0] / 256.0);
    /* IEEE 1789: 1,25 kHz felett nincs villogás-kockázat. Ha a hatásos kitöltés < 1 lépés, a dither
     * f = 25 kHz × (tört rész) gyakorisággal ad impulzust – az alatt a kód alatt, ahol ez < 1250 Hz. */
    uint32_t p_flicker = 0;
    for (uint32_t p = 1; p <= 65535; p++) {
        led_set_channel(&eng, 0, (uint16_t)p, 0);
        led_tick(&eng, 1);
        uint32_t v = eng.eff_fine[0];
        if (v >= 256u || 25000.0 * (double)v / 256.0 >= 1250.0) { p_flicker = p; break; }
    }
    printf("  a dither 1,25 kHz alatt csak az 1..%u érzeti kódokon (%.4f %% fényerő alatt)\n", p_flicker - 1,
           100.0 * (double)led_perceptual_to_light((float)p_flicker / 65535.0f));
    CHECK(worst < 0.005); /* fél százalék alatt: szabad szemmel nem látható lépcső */
    CHECK(p_flicker < 100);
    CHECK(distinct > 60000);
}

int main(void)
{
    test_curve();
    test_transition();
    test_dither();
    test_deadtime();
    test_not_configured();
    test_limit();
    test_limit_overestimate();
    test_trip();
    test_drain_diag();
    test_selftest();
    test_low_end_report();
    return test_summary();
}
