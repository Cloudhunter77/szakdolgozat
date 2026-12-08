/*
 * Relémodul firmware (STM32L433RCT3) – #38.
 * A logika a hardverfüggetlen magban van (modul-fw/core/relay_app + relay_engine, modul-protokoll);
 * itt csak a hardver: REL1–4 (PB12–15 → ULN2803A, aktív magas), VIN_SENSE (PB1, a tekercsek 24 / 12 V-ja,
 * 150k/10k), VBUS_SENSE (PC1, 10k/10k), CT_SENSE (PA0 – az áramváltó, v2: D37; most csak kiírjuk).
 *
 * Indulás: órajel → HW-ID (2 = 24 V-os, 4 = 12 V-os tekercs; 15 = a firmware-ből: 24 V) → a kimenetek KI →
 * a protokoll (hello → node-ID) → a vezérlő beállítása (D128) után kapcsolhatók. Érvénytelen HW-ID-vel a
 * kimenetek KI maradnak. Debug: USART3 (J1, 115200), 5 s-onként egy állapotsor.
 */
#include <stdio.h>

#include "adc_hw.h"
#include "board.h"
#include "can_hw.h"
#include "mp_regs.h"
#include "relay_app.h"

#define EMCY_INTERNAL 0x6100u /* CANopen: belső hiba (itt: érvénytelen HW-ID) */

#define REL_PINS (GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15)
#define VIN_DIV_NUM 160u /* (150k + 10k) / 10k */
#define VIN_DIV_DEN 10u
#define VBUS_DIV 2u

enum { A_VIN, A_VBUS, A_CT, A_VREF, A_TMCU, A_COUNT };
static const uint32_t s_adc_ch[A_COUNT] = {
    [A_VIN] = BOARD_ADC_PB1_VIN, [A_VBUS] = BOARD_ADC_PC1_VBUS, [A_CT] = BOARD_ADC_PA0,
    [A_VREF] = ADC_CHANNEL_VREFINT, [A_TMCU] = ADC_CHANNEL_TEMPSENSOR,
};

static relay_app_t s_app;
static bool s_hw_ok;

static bool hw_can_send(void *ctx, const mp_frame_t *f)
{
    (void)ctx;
    return can_hw_send(f);
}

/* bit0 = K1 → PB12 … bit3 = K4 → PB15; érvénytelen HW-ID-vel minden KI */
static void hw_set_outputs(void *ctx, uint8_t mask)
{
    (void)ctx;
    if (!s_hw_ok) mask = 0;
    uint32_t set = (uint32_t)(mask & 0x0Fu) << 12;
    GPIOB->BSRR = set | ((REL_PINS & ~set) << 16); /* egy írással: a pár két relése egyszerre vált */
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

static void gpio_init(void)
{
    /* REL1–4 alacsony már a kimenetté állítás előtt: bekapcsoláskor minden KI */
    HAL_GPIO_WritePin(GPIOB, REL_PINS, GPIO_PIN_RESET);
    GPIO_InitTypeDef g = {0};
    g.Pin = REL_PINS;
    g.Mode = GPIO_MODE_OUTPUT_PP;
    g.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &g);

    g = (GPIO_InitTypeDef){0};
    g.Mode = GPIO_MODE_ANALOG_ADC_CONTROL;
    g.Pin = GPIO_PIN_1;
    HAL_GPIO_Init(GPIOB, &g); /* PB1 VIN_SENSE */
    g.Pin = GPIO_PIN_1;
    HAL_GPIO_Init(GPIOC, &g); /* PC1 VBUS_SENSE */
    g.Pin = GPIO_PIN_0;
    HAL_GPIO_Init(GPIOA, &g); /* PA0 CT_SENSE */
}

static uint8_t hw_type_of(uint8_t band)
{
    switch (band) {
    case BOARD_BAND_RELAY_24V: return MP_HW_TYPE_RELAY_24V;
    case BOARD_BAND_RELAY_12V: return MP_HW_TYPE_RELAY_12V;
    case BOARD_BAND_FIRMWARE: return MP_HW_TYPE_RELAY_24V; /* a fajta a firmware-ből; a tekercs: 24 V */
    default: return 0;
    }
}

int main(void)
{
    board_init();

    uint8_t hw_id, hw_rev;
    board_read_bands(&hw_id, &hw_rev);
    uint8_t hw_type = hw_type_of(hw_id);
    s_hw_ok = hw_type != 0;

    uint8_t uid[12];
    board_uid(uid);

    gpio_init();
    board_adc_start(s_adc_ch, A_COUNT);

    s_app.hw = (relay_app_hw_t){
        .ctx = &s_app,
        .can_send = hw_can_send,
        .set_outputs = hw_set_outputs,
        .identify = hw_identify,
        .reset = hw_reset,
        .enter_bootloader = hw_bootloader,
    };
    relay_app_init(&s_app, uid, s_hw_ok ? hw_type : MP_HW_TYPE_RELAY_24V, hw_rev, board_ms());
    printf("Relémodul fw %u.%u · UID32 %08lx · tekercs %s\r\n", RELAY_APP_FW_MAJOR, RELAY_APP_FW_MINOR,
           (unsigned long)s_app.node.uid32, hw_type == MP_HW_TYPE_RELAY_12V ? "12 V" : "24 V");

    if (!can_hw_init()) printf("HIBA: a CAN nem indult\r\n");
    if (!s_hw_ok) {
        printf("HIBA: a HW-ID %u, nem relémodul (2 / 4) – a kimenetek KI maradnak\r\n", hw_id);
        mp_node_set_errors(&s_app.node, MP_ERR_HW_ID, 0, EMCY_INTERNAL);
    }
    board_wdg_start();

    uint32_t last = board_ms(), next_meas = last + 50u, next_print = last + 1000u;
    bool configured = false;
    for (;;) {
        uint32_t now = board_ms();
        mp_frame_t f;
        while (can_hw_recv(&f)) relay_app_rx(&s_app, &f, now);

        if (now != last) {
            last = now;
            s_app.can_errors = can_hw_errors();
            s_app.can_busoff = can_hw_busoffs();
            relay_app_tick(&s_app, now);

            if (s_app.eng.configured != configured) {
                configured = s_app.eng.configured;
                printf("beállítás %s\r\n", configured ? "megjött – a kimenetek kapcsolhatók" : "törölve – minden KI");
            }
            board_led_mode(!s_hw_ok || s_app.node.state == MP_STATE_ERROR ? BOARD_LED_ERROR
                           : s_app.node.node_id                           ? BOARD_LED_RUN
                                                                          : BOARD_LED_WAIT_ID);
            board_led_tick(now);
        }

        /* 10 Hz: mérések (a puffer 8 kör átlaga) */
        if ((int32_t)(now - next_meas) >= 0) {
            next_meas = now + 100u;
            s_app.vbus_mv = (uint16_t)(board_adc_mv(A_VBUS) * VBUS_DIV);
            s_app.mcu_temp = board_adc_mcu_temp();
            s_app.temp = s_app.mcu_temp; /* a relélapon nincs külön hőmérő: az MCU-é a legközelebbi */
            relay_app_set_vin(&s_app, (uint16_t)((uint32_t)board_adc_mv(A_VIN) * VIN_DIV_NUM / VIN_DIV_DEN));
        }

        can_hw_poll();
        board_wdg_kick();

        if ((int32_t)(now - next_print) >= 0) {
            next_print = now + 5000u;
            printf("[%lu s] node %u, állapot 0x%02x, hibák 0x%08lx, CAN TEC/REC 0x%04x, bus-off %u\r\n",
                   (unsigned long)(now / 1000u), s_app.node.node_id, s_app.node.state,
                   (unsigned long)s_app.node.err_flags, can_hw_errors(), can_hw_busoffs());
            printf("relék %c%c%c%c (kért %02x, jelzők %02x) · VIN %u mV · VBUS %u mV · CT %u mV · VDDA %u mV · MCU %d °C\r\n",
                   (s_app.eng.out & 1u) ? '1' : '-', (s_app.eng.out & 2u) ? '2' : '-', (s_app.eng.out & 4u) ? '3' : '-',
                   (s_app.eng.out & 8u) ? '4' : '-', s_app.eng.req, s_app.eng.flags, s_app.vin_mv, s_app.vbus_mv,
                   board_adc_mv(A_CT), board_adc_vdda_mv(), s_app.mcu_temp / 10);
        }
        __WFI(); /* a SysTick (1 ms) és a CAN-vétel ébreszt */
    }
}
