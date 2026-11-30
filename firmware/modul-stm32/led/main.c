/*
 * LED-modul firmware (STM32L433RCT3) – #10, #35.
 * A modul logikája a hardverfüggetlen magban van (modul-fw/core/led_app + led_engine, modul-protokoll);
 * itt csak a hardver összekötése: CAN (can_hw), PWM / védelem / mérések (led_hw), állapot-LED, watchdog.
 *
 * Indulás: órajel → HW-ID / HW_REV → a hardver (a kimenetek KI) → a protokoll (hello → node-ID) →
 * a vezérlő beállítása (D128) után DRV_EN + MOE. Debug: USART3 (J1, 115200), 5 s-onként egy állapotsor.
 */
#include <stdio.h>

#include "board.h"
#include "can_hw.h"
#include "led_app.h"
#include "led_hw.h"
#include "mp_regs.h"

#define EMCY_INTERNAL 0x6100u /* CANopen: belső szoftver-/hardverhiba (itt: érvénytelen HW-ID) */

static led_app_t s_app;

static bool hw_can_send(void *ctx, const mp_frame_t *f)
{
    (void)ctx;
    return can_hw_send(f);
}

static void hw_set_trip(void *ctx, uint16_t ma)
{
    (void)ctx;
    led_hw_set_trip_ma(ma);
}

static void hw_rearm(void *ctx)
{
    (void)ctx;
    led_hw_rearm();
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

int main(void)
{
    board_init();

    uint8_t hw_id, hw_rev;
    board_read_bands(&hw_id, &hw_rev);
    bool hw_ok = hw_id == BOARD_BAND_LED || hw_id == BOARD_BAND_FIRMWARE;

    uint8_t uid[12];
    board_uid(uid);

    s_app.hw = (led_app_hw_t){
        .ctx = &s_app,
        .can_send = hw_can_send,
        .set_trip_ma = hw_set_trip,
        .rearm = hw_rearm,
        .identify = hw_identify,
        .reset = hw_reset,
        .enter_bootloader = hw_bootloader,
    };
    led_hw_init(&s_app); /* a led_app_init már a DAC-ot állítja (set_trip_ma) */
    led_app_init(&s_app, uid, hw_rev, LED_HW_PWM_FULL, board_ms());
    printf("LED-modul fw %u.%u · UID32 %08lx\r\n", LED_APP_FW_MAJOR, LED_APP_FW_MINOR, (unsigned long)s_app.node.uid32);

    if (!can_hw_init()) printf("HIBA: a CAN nem indult\r\n");
    led_hw_start();
    if (!hw_ok) {
        printf("HIBA: a HW-ID %u, nem LED-modul (1) – a kimenetek tiltva maradnak\r\n", hw_id);
        mp_node_set_errors(&s_app.node, MP_ERR_HW_ID, 0, EMCY_INTERNAL);
    }
    board_wdg_start();

    uint32_t last = board_ms(), next_print = last + 1000u;
    for (;;) {
        uint32_t now = board_ms();
        mp_frame_t f;
        while (can_hw_recv(&f)) led_app_rx(&s_app, &f, now);

        if (now != last) {
            last = now;
            s_app.can_errors = can_hw_errors();
            s_app.can_busoff = can_hw_busoffs();
            led_app_tick(&s_app, now);

            /* a kimenetek: csak érvényes HW-ID-vel és a vezérlő beállítása után (D128) */
            bool want = hw_ok && s_app.eng.cfg.configured;
            static bool enabled;
            if (want != enabled) {
                enabled = want;
                led_hw_enable(want);
                printf("kimenetek %s\r\n", want ? "engedélyezve" : "tiltva");
            }

            board_led_mode(!hw_ok || s_app.node.state == MP_STATE_ERROR ? BOARD_LED_ERROR
                           : s_app.node.node_id                         ? BOARD_LED_RUN
                                                                        : BOARD_LED_WAIT_ID);
            board_led_tick(now);
        }
        led_hw_poll(now);
        can_hw_poll();
        board_wdg_kick();

        if ((int32_t)(now - next_print) >= 0) {
            next_print = now + 5000u;
            printf("[%lu s] node %u, állapot 0x%02x, hibák 0x%08lx, CAN TEC/REC 0x%04x, bus-off %u\r\n",
                   (unsigned long)(now / 1000u), s_app.node.node_id, s_app.node.state,
                   (unsigned long)s_app.node.err_flags, can_hw_errors(), can_hw_busoffs());
            led_hw_print();
        }
        __WFI(); /* a SysTick (1 ms) és a CAN-vétel ébreszt */
    }
}
