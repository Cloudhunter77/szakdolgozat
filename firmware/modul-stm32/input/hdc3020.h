/*
 * HDC3020 (TI) hőmérséklet- és páratartalom-mérő, I²C1 (PB8 SCL / PB9 SDA, 4k7 felhúzás, 100 kHz), cím 0x44
 * (ADDR = ADDR1 = GND). Egyszeri mérés kérésre (0x2400, a legjobb ismételhetőség), ~12,5 ms múlva 6 bájt:
 * T (2 + CRC), RH (2 + CRC); CRC-8, polinom 0x31, kezdőérték 0xFF.
 * Blokkol: egy átvitel 100 kHz-en < 1 ms – a főciklus 1 ms-os ütemét legfeljebb egyszer csúsztatja.
 */
#ifndef HDC3020_H
#define HDC3020_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void hdc3020_init(void);
/* a főciklusból: period_ms-onként mér; ha új érték van, igaz, és kitölti a kimenetet */
bool hdc3020_poll(uint32_t now_ms, uint32_t period_ms, int16_t *temp_cdeg, uint16_t *rh_cpct);
bool hdc3020_ok(void); /* az utolsó mérés sikerült */
uint32_t hdc3020_errors(void);

#ifdef __cplusplus
}
#endif

#endif /* HDC3020_H */
