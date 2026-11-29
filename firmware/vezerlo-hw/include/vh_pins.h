/*
 * Vezérlő v1 (NYÁK) – lábkiosztás. Forrás: docs/kontextus/VEZERLO-SPEC.md 3.2.
 * A DevKitC-1-es demók (esphome-demo, matter-c6) lábai ezen a lapon MÁST jelentenek.
 */
#ifndef VH_PINS_H
#define VH_PINS_H

#include "driver/gpio.h"

#define VH_PIN_VIN_SENSE GPIO_NUM_0  /* ADC1_CH0: +24V_P / 16 (150 k / 10 k) */
#define VH_PIN_VBUS_SENSE GPIO_NUM_1 /* ADC1_CH1: V_BUS / 5,545 (100 k / 22 k) */
#define VH_PIN_W5500_MISO GPIO_NUM_2
#define VH_PIN_W5500_INT GPIO_NUM_3  /* 10 k felhúzás, alacsony aktív */
#define VH_PIN_LORA_DIO1 GPIO_NUM_4  /* D68, v1-ben nincs beültetve */
#define VH_PIN_EXP_GPIO5 GPIO_NUM_5  /* J8 bővítő */
#define VH_PIN_W5500_SCLK GPIO_NUM_6
#define VH_PIN_W5500_MOSI GPIO_NUM_7
#define VH_PIN_RGB GPIO_NUM_8        /* WS2812B a 74HCT14-en át (strapping, 10 k felhúzás) */
#define VH_PIN_BOOT GPIO_NUM_9       /* SW2, alacsony = lenyomva (strapping) */
#define VH_PIN_W5500_CS GPIO_NUM_10
#define VH_PIN_W5500_RST GPIO_NUM_11 /* + LoRa NRST (közös) */
#define VH_PIN_CAN_TX GPIO_NUM_18    /* TWAI0 → TCAN1044AV TXD */
#define VH_PIN_CAN_RX GPIO_NUM_19
#define VH_PIN_VBUS_EN GPIO_NUM_20   /* alacsony = V_BUS KI (D9-en át az eFuse EN-jét húzza le) */
#define VH_PIN_VBUS_FAULT GPIO_NUM_21 /* TPS2595 FLT, alacsony = hiba (R34 felhúzás) */
#define VH_PIN_LORA_CS GPIO_NUM_22
#define VH_PIN_LORA_BUSY GPIO_NUM_23

/* osztók (feszültség a lábon × arány = mért feszültség) */
#define VH_VIN_DIV_NUM 160u  /* (150 k + 10 k) / 10 k */
#define VH_VIN_DIV_DEN 10u
#define VH_VBUS_DIV_NUM 122u /* (100 k + 22 k) / 22 k */
#define VH_VBUS_DIV_DEN 22u

#endif /* VH_PINS_H */
