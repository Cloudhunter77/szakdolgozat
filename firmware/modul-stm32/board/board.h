/*
 * Modulmag (STM32L433RCT3) – a lap közös hardverrétege, minden modulnak (MODULMAG-SPEC, D78/D79).
 *   órajel: HSE 8 MHz (Y1) → PLL → 80 MHz (SYSCLK = HCLK = PCLK1 = PCLK2)
 *   PC13 állapot-LED (nyelő, aktív alacsony) · PC0 HW-ID · PB0 HW_REV · PC1 VBUS_SENSE (ADC)
 *   USART3 PC4/PC5 (J1 debug, 115200 8N1 – printf) · IWDG ~1 s
 */
#ifndef BOARD_H
#define BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32l4xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_SYSCLK_HZ 80000000u

/* HW-ID / HW_REV sávok (MODULMAG-SPEC 3.5, D71) */
#define BOARD_BAND_ERROR 0u
#define BOARD_BAND_LED 1u
#define BOARD_BAND_RELAY_24V 2u
#define BOARD_BAND_INPUT 3u
#define BOARD_BAND_RELAY_12V 4u
#define BOARD_BAND_FIRMWARE 15u

void board_init(void);     /* HAL, órajel, GPIO, UART – a legelső hívás */
uint32_t board_ms(void);   /* ms az indulás óta */
void board_uid(uint8_t uid[12]);

/* Egyszeri mérés a HW-ID (PC0) és a HW_REV (PB0) osztóján → sáv 0..15. Az ADC-t utána elengedi (deinit),
 * ezért a modul saját ADC-beállítása előtt kell hívni. */
void board_read_bands(uint8_t *hw_id, uint8_t *hw_rev);

/* Állapot-LED: alapminta + azonosítás (gyors villogás `seconds` másodpercig) */
typedef enum {
    BOARD_LED_WAIT_ID,  /* nincs node-ID: lassú villogás (1 Hz) */
    BOARD_LED_RUN,      /* működik: folyamatos */
    BOARD_LED_ERROR,    /* hiba: dupla villanás */
} board_led_mode_t;
void board_led_mode(board_led_mode_t m);
void board_led_identify(uint8_t seconds);
void board_led_tick(uint32_t now_ms);

void board_wdg_start(void); /* ~1 s; debug alatt áll */
void board_wdg_kick(void);
void board_reset(void) __attribute__((noreturn));

/* Hibakezelés: a HAL-hívások hibája (fejlesztéskor UART-ra, majd újraindítás) */
void board_fail(const char *what) __attribute__((noreturn));

#ifdef __cplusplus
}
#endif

#endif /* BOARD_H */
