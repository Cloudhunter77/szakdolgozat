/*
 * LED-modul – a hardverréteg (D43, D53, D65, D78, D79, D99, D125).
 *
 *   PWM 25 kHz, 3200 lépés (80 MHz): CH1–CH3 = TIM1 CH1–3 (PA8–PA10), CH4–CH5 = TIM15 CH1–2 (PB14/PB15),
 *   CH6 = TIM16 CH1 (PB8). A CCR-eket időzítőnként egy-egy körkörös DMA tölti (update-esemény, burst),
 *   1 ms-os félpufferekkel; a félpuffer-megszakítás hívja a motor led_fill()-jét.
 *   D99 – a bemeneti kondenzátor (C203) ripple-árama ellen a kapcsolások szét vannak húzva:
 *     · a három időzítő 1/3 periódussal eltolva fut (TIM1: 0, TIM15: 1/3, TIM16: 2/3);
 *     · a CH2 és a CH5 a periódus VÉGÉN kapcsol be (PWM mód 2), a többi az elején.
 *   Túláram (D53): I_SENSE (PA3) → COMP2+ ; DAC1_OUT1 (PA4) → COMP2− ; COMP2 → TIM1/TIM15/TIM16 BRK →
 *     a hardver azonnal lekapcsolja mindhárom időzítő kimenetét (MOE = 0, a kimenetek alacsonyak).
 *   Mérések (ADC1, körkörös DMA): I_SENSE (4× egy körben), VBUS, V_RAIL, VIN, T_SENSE, DS1–DS6, VREFINT, MCU-hő.
 *   DRV_EN (PB12): a három UCC27524 engedélyezése – csak a beállítás után megy fel.
 */
#ifndef LED_HW_H
#define LED_HW_H

#include <stdbool.h>
#include <stdint.h>

#include "led_app.h"

#ifdef __cplusplus
extern "C" {
#endif

#define LED_HW_PWM_FULL 3200u    /* 80 MHz / 25 kHz */
#define LED_HW_DMA_PERIODS 25u   /* félpuffer = 25 periódus = 1 ms */

/* A mérőosztók (a KiCad-rajzból, 2026-11-30) */
#define LED_HW_I_MA_PER_MV 20u          /* 1 mΩ (R209) × INA181A2 (50×) = 50 mV/A */
#define LED_HW_RAIL_DIV_NUM 110u        /* R203 100k / R204 10k → × 11 */
#define LED_HW_RAIL_DIV_DEN 10u
#define LED_HW_VIN_DIV_NUM 160u         /* R290 150k / R291 10k → × 16 */
#define LED_HW_VIN_DIV_DEN 10u
#define LED_HW_DRAIN_DIV_NUM 526u       /* R26x 470k / R27x 56k → × 9,39 */
#define LED_HW_DRAIN_DIV_DEN 56u
#define LED_HW_VBUS_DIV 2u              /* R3 / R4 10k / 10k */

void led_hw_init(led_app_t *app);  /* időzítők, DMA, DAC, COMP, ADC – a kimenetek KI */
void led_hw_start(void);           /* számlálók + DMA indul (a kimenetek továbbra is KI) */
void led_hw_enable(bool on);       /* DRV_EN + MOE (a HW-ID és a beállítás után) */
void led_hw_set_trip_ma(uint16_t ma);
void led_hw_rearm(void);           /* break után: MOE vissza (ha a túláram már elmúlt) */
void led_hw_poll(uint32_t now_ms); /* a főciklusból: mérések → led_app, önteszt */
void led_hw_print(void);           /* a mérések a debug-UART-ra */

#ifdef __cplusplus
}
#endif

#endif /* LED_HW_H */
