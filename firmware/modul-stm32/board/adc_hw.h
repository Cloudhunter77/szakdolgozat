/*
 * Modulmag – egyszerű, folyamatos ADC-mérés a relé- és a bemeneti modulnak (a LED-modulé saját: led_hw.c).
 * ADC1 folyamatos pásztázás, DMA1 Ch1 körkörösen egy 8 körös pufferbe, megszakítás nélkül; az átlagot a
 * hívó kéri le (board_adc_mv), amikor kell. Ha a listában van ADC_CHANNEL_VREFINT, a VDDA abból számol
 * (különben 3300 mV), ha ADC_CHANNEL_TEMPSENSOR, az MCU hőmérséklete is lekérhető.
 * A board_read_bands() után kell indítani (az ADC-t az elengedi).
 */
#ifndef ADC_HW_H
#define ADC_HW_H

#include <stdbool.h>
#include <stdint.h>

#include "stm32l4xx_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BOARD_ADC_MAX 16u

/* Az L433 ADC1-csatornái a modulmag lábain (RM0394, adatlap) */
#define BOARD_ADC_PA0 ADC_CHANNEL_5
#define BOARD_ADC_PC1_VBUS ADC_CHANNEL_2
#define BOARD_ADC_PB1_VIN ADC_CHANNEL_16

/* A lábakat a hívó állítja analóg módba (GPIO_MODE_ANALOG_ADC_CONTROL). */
void board_adc_start(const uint32_t *channels, uint8_t n);
uint16_t board_adc_mv(uint8_t idx);  /* a lábon mért feszültség (mV), a puffer átlaga */
uint16_t board_adc_vdda_mv(void);
int16_t board_adc_mcu_temp(void);    /* 0,1 °C; 0, ha a TEMPSENSOR nincs a listában */

#ifdef __cplusplus
}
#endif

#endif /* ADC_HW_H */
