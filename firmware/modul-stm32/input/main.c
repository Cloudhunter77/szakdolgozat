/*
 * Általános bemeneti modul firmware (STM32L433RCT3) – #38, D100.
 * A logika a hardverfüggetlen magban van (modul-fw/core/input_app + input_engine, modul-protokoll);
 * itt csak a hardver:
 *   IN0–IN6 = PA0–PA6 (10 k soros + 10 nF, a felhúzás a csatlakozó oldalán; az osztó R350–R356 alapból DNP):
 *     digitális módban sima bemenet, 1 ms-onként olvasva (a pergésmentesítés a magban);
 *     analóg módban ADC (ADC1_IN5–IN11) – a lábon mért mV (osztóval a valódi jel ennek a többszöröse);
 *     a módot a vezérlő írja (MP_REG_IN_MODE), a láb itt követi.
 *   HDC3020 az I²C1-en (PB8/PB9) – 2 s-onként mér, a mag a beállított periódussal küldi.
 *   HDC_ALERT (PC2): sima bemenet, most nem használt (MODULMAG-SPEC 7: nem kaphat EXTI-t).
 *   VBUS_SENSE (PC1, 10k/10k).
 * Debug: USART3 (J1, 115200), 5 s-onként egy állapotsor.
 */
#include <stdio.h>

#include "adc_hw.h"
#include "board.h"
#include "can_hw.h"
#include "hdc3020.h"
#include "input_app.h"
#include "mp_regs.h"

#define EMCY_INTERNAL 0x6100u /* CANopen: belső hiba (itt: érvénytelen HW-ID) */
#define IN_PINS 0x7Fu         /* PA0–PA6 */
#define VBUS_DIV 2u
#define ENV_MEAS_MS 2000u
#define ANALOG_MS 50u

enum { A_IN0 = 0, A_VBUS = IN_N, A_VREF, A_TMCU, A_COUNT };
static const uint32_t s_adc_ch[A_COUNT] = {
    ADC_CHANNEL_5, ADC_CHANNEL_6, ADC_CHANNEL_7, ADC_CHANNEL_8, ADC_CHANNEL_9, ADC_CHANNEL_10, ADC_CHANNEL_11, /* PA0–PA6 */
    [A_VBUS] = BOARD_ADC_PC1_VBUS, [A_VREF] = ADC_CHANNEL_VREFINT, [A_TMCU] = ADC_CHANNEL_TEMPSENSOR,
};

static input_app_t s_app;
static uint8_t s_pin_mode[IN_N];

static bool hw_can_send(void *ctx, const mp_frame_t *f)
{
    (void)ctx;
    return can_hw_send(f);
}

static void hw_identify(void *ctx, uint8_t seconds)
{
    (void)ctx;
    board_led_identify(seconds);
}

static void hw_reset(void *ctx)
{
    (void)ctx;
    board_reset();
}

static void hw_bootloader(void *ctx)
{
    (void)ctx;
    printf("bootloader-kérés – a CAN-bootloader (#37) még nincs: újraindítás\r\n");
    board_reset();
}

/* A láb a bemenet módját követi: digitális → bemenet (Schmitt-trigger), analóg / KI → analóg mód */
static void pin_apply(uint8_t i, uint8_t mode)
{
    GPIO_InitTypeDef g = {0};
    g.Pin = 1u << i;
    g.Mode = mode == MP_IN_MODE_DIGITAL ? GPIO_MODE_INPUT : GPIO_MODE_ANALOG_ADC_CONTROL;
    g.Pull = GPIO_NOPULL; /* a felhúzás a csatlakozó oldalán (10 k) */
    HAL_GPIO_Init(GPIOA, &g);
    s_pin_mode[i] = mode;
}

static void pins_follow_modes(void)
{
    for (uint8_t i = 0; i < IN_N; i++)
        if (s_app.eng.mode[i] != s_pin_mode[i]) pin_apply(i, s_app.eng.mode[i]);
}

static void gpio_init(void)
{
    for (uint8_t i = 0; i < IN_N; i++) pin_apply(i, s_app.eng.mode[i]);

    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_2;
    g.Mode = GPIO_MODE_INPUT;
    g.Pull = GPIO_NOPULL; /* R373 10 k felhúzás */
    HAL_GPIO_Init(GPIOC, &g); /* PC2 HDC_ALERT */

    g = (GPIO_InitTypeDef){0};
    g.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;
    g.Pin = GPIO_PIN_1;
    HAL_GPIO_Init(GPIOC, &g); /* PC1 VBUS_SENSE */
}

static uint8_t read_inputs(void) { return (uint8_t)(GPIOA->IDR & IN_PINS); }

int main(void)
{
    board_init();

    uint8_t hw_id, hw_rev;
    board_read_bands(&hw_id, &hw_rev);
    bool hw_ok = hw_id == BOARD_BAND_INPUT || hw_id == BOARD_BAND_FIRMWARE;

    uint8_t uid[12];
    board_uid(uid);

    s_app.hw = (input_app_hw_t){
        .ctx = &s_app,
        .can_send = hw_can_send,
        .identify = hw_identify,
        .reset = hw_reset,
        .enter_bootloader = hw_bootloader,
    };
    input_app_init(&s_app, uid, hw_rev, board_ms());
    gpio_init(); /* a mag alapmódja (digitális) szerint – az első mintavétel előtt */
    board_adc_start(s_adc_ch, A_COUNT);
    hdc3020_init();
    printf("Bemeneti modul fw %u.%u · UID32 %08lx\r\n", INPUT_APP_FW_MAJOR, INPUT_APP_FW_MINOR,
           (unsigned long)s_app.node.uid32);

    if (!can_hw_init()) printf("HIBA: a CAN nem indult\r\n");
    if (!hw_ok) {
        /* a bemenetek csak olvasnak – a modul működhet, de a vezérlő a hibát látja */
        printf("HIBA: a HW-ID %u, nem bemeneti modul (3)\r\n", hw_id);
        mp_node_set_errors(&s_app.node, MP_ERR_HW_ID, 0, EMCY_INTERNAL);
    }
    board_wdg_start();

    uint32_t last = board_ms(), next_analog = last + 100u, next_meas = last + 100u, next_print = last + 1000u;
    bool configured = false;
    for (;;) {
        uint32_t now = board_ms();
        mp_frame_t f;
        while (can_hw_recv(&f)) input_app_rx(&s_app, &f, now);

        if (now != last) {
            last = now;
            pins_follow_modes();
            s_app.can_errors = can_hw_errors();
            s_app.can_busoff = can_hw_busoffs();
            input_app_tick(&s_app, now, read_inputs());

            if (s_app.configured != configured) {
                configured = s_app.configured;
                printf("beállítás %s\r\n", configured ? "megjött – az élek mennek a vezérlőnek" : "törölve");
            }
            board_led_mode(!hw_ok || s_app.node.state == MP_STATE_ERROR ? BOARD_LED_ERROR
                           : s_app.node.node_id                         ? BOARD_LED_RUN
                                                                        : BOARD_LED_WAIT_ID);
            board_led_tick(now);
        }

        /* 20 Hz: az analóg módú bemenetek (a mag csak a ≥ delta változást küldi) */
        if ((int32_t)(now - next_analog) >= 0) {
            next_analog = now + ANALOG_MS;
            for (uint8_t i = 0; i < IN_N; i++)
                if (s_pin_mode[i] == MP_IN_MODE_ANALOG) input_app_set_analog(&s_app, i, board_adc_mv(A_IN0 + i));
        }
        /* 10 Hz: táp, MCU-hő */
        if ((int32_t)(now - next_meas) >= 0) {
            next_meas = now + 100u;
            s_app.vbus_mv = (uint16_t)(board_adc_mv(A_VBUS) * VBUS_DIV);
            s_app.mcu_temp = board_adc_mcu_temp();
        }
        int16_t t;
        uint16_t rh;
        if (hdc3020_poll(now, ENV_MEAS_MS, &t, &rh)) input_app_set_env(&s_app, t, rh);

        can_hw_poll();
        board_wdg_kick();

        if ((int32_t)(now - next_print) >= 0) {
            next_print = now + 5000u;
            printf("[%lu s] node %u, állapot 0x%02x, hibák 0x%08lx, CAN TEC/REC 0x%04x, bus-off %u\r\n",
                   (unsigned long)(now / 1000u), s_app.node.node_id, s_app.node.state,
                   (unsigned long)s_app.node.err_flags, can_hw_errors(), can_hw_busoffs());
            printf("bemenetek:");
            for (uint8_t i = 0; i < IN_N; i++) {
                if (s_pin_mode[i] == MP_IN_MODE_DIGITAL) printf(" %u", (s_app.eng.stable >> i) & 1u);
                else if (s_pin_mode[i] == MP_IN_MODE_ANALOG) printf(" %umV", board_adc_mv(A_IN0 + i));
                else printf(" -");
            }
            if (hdc3020_ok())
                printf(" · %d,%02d °C, %u,%02u %%", s_app.env_temp / 100, (s_app.env_temp < 0 ? -s_app.env_temp : s_app.env_temp) % 100,
                       s_app.env_rh / 100, s_app.env_rh % 100);
            else
                printf(" · HDC3020 nincs (%lu hiba)", (unsigned long)hdc3020_errors());
            printf(" · VBUS %u mV · VDDA %u mV · MCU %d °C\r\n", s_app.vbus_mv, board_adc_vdda_mv(), s_app.mcu_temp / 10);
        }
        __WFI(); /* a SysTick (1 ms) és a CAN-vétel ébreszt */
    }
}
