/*
 * Vezérlő v1 – hardverréteg (ESP-IDF komponens). A teszt-firmware (vezerlo-teszt) és a release (vezerlo-c6)
 * is ezt használja: ADC, V_BUS-kapcsoló, RGB LED, BOOT gomb, W5500 (nyers SPI), CAN (TWAI0), bekapcsolási önteszt.
 */
#ifndef VH_H
#define VH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "mp_proto.h"
#include "vh_pins.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---- ADC (VIN_SENSE, VBUS_SENSE) ---- */
typedef enum { VH_ADC_VIN = 0, VH_ADC_VBUS = 1 } vh_adc_ch_t;
typedef enum { VH_ATTEN_6DB = 0, VH_ATTEN_12DB = 1 } vh_atten_t;

esp_err_t vh_adc_init(void);
/* pin_mv: a lábon mért (kalibrált) feszültség, raw: nyers átlag; 16 minta átlaga */
esp_err_t vh_adc_read(vh_adc_ch_t ch, vh_atten_t atten, int *pin_mv, int *raw);
/* a mért feszültség az osztó előtt, mV (12 dB-lel – lásd README: a 6 dB-es tartomány ellenőrzendő) */
int vh_vin_mv(void);
int vh_vbus_mv(void);

/* ---- V_BUS, BOOT ---- */
void vh_gpio_init(void); /* V_BUS BE marad (a hardver alapállása), a LoRa CS magasra */
void vh_vbus_set(bool on);
bool vh_vbus_is_on(void);
bool vh_vbus_fault(void); /* igaz = a TPS2595 hibát jelez (FLT alacsony) */
bool vh_boot_pressed(void);

/* ---- RGB LED (WS2812B, GRB) ---- */
esp_err_t vh_rgb_init(void);
void vh_rgb_set(uint8_t r, uint8_t g, uint8_t b);

/* ---- W5500 (nyers SPI; a release az esp_eth W5500-meghajtóját használja majd ugyanezen a buszon) ---- */
#define VH_W5500_VERSIONR 0x0039
#define VH_W5500_PHYCFGR 0x002E
#define VH_W5500_SHAR 0x0009
#define VH_W5500_VERSION 0x04

esp_err_t vh_w5500_init(uint32_t clock_hz);
void vh_w5500_deinit(void);
void vh_w5500_reset(void); /* RSTn 1 ms alacsony, utána 10 ms várakozás (PLL) – a LoRa NRST is ezen van */
esp_err_t vh_w5500_read(uint16_t addr, uint8_t block, uint8_t *buf, uint8_t len);
esp_err_t vh_w5500_write(uint16_t addr, uint8_t block, const uint8_t *buf, uint8_t len);
/* élesztéshez: nyers átvitel, belső fel-/lehúzás a MISO-n (+1 / −1 / 0 = nincs), RSTn tartása */
esp_err_t vh_w5500_raw(const uint8_t *tx, uint8_t *rx, uint8_t len);
void vh_w5500_miso_pull(int mode);
void vh_w5500_hold_reset(bool hold);

/* ---- CAN (TWAI0, a TCAN1044AV-on át) ---- */
typedef enum { VH_CAN_NORMAL = 0, VH_CAN_SELFTEST, VH_CAN_LISTEN } vh_can_mode_t;

typedef struct {
    bool running;
    vh_can_mode_t mode;
    uint32_t bitrate;
    uint8_t state; /* twai_error_state_t: 0 active, 1 warning, 2 passive, 3 bus-off */
    uint16_t tec, rec;
    uint32_t bus_errors;
    uint32_t tx_ok, tx_fail, rx, rx_dropped;
    uint32_t err_bit, err_stuff, err_form, err_ack, err_arb;
} vh_can_status_t;

esp_err_t vh_can_start(vh_can_mode_t mode, uint32_t bitrate);
void vh_can_stop(void);
esp_err_t vh_can_send(const mp_frame_t *f, int timeout_ms);
bool vh_can_recv(mp_frame_t *f, int timeout_ms);
void vh_can_get_status(vh_can_status_t *st);
esp_err_t vh_can_recover(void);
const char *vh_can_state_name(uint8_t state);

/* ---- bekapcsolási önteszt (POST) ---- */
typedef enum { VH_OK = 0, VH_WARN, VH_FAIL, VH_SKIP } vh_result_t;

typedef struct {
    int vin_mv, vbus_mv;
    bool usb_only; /* nincs 24 V */
    bool vbus_fault;
    vh_result_t vin, vbus, w5500, can, flash;
    uint8_t w5500_version;
    uint32_t flash_bytes;
    int can_sent, can_back;
    vh_can_status_t can_st;
    uint8_t mac[6];
    char vin_note[64], vbus_note[64], w5500_note[96], can_note[112];
} vh_post_t;

/* A CAN-tesztet self-test módban futtatja, utána a CAN-t leállítja. A hívó indítsa újra a saját módjában. */
vh_result_t vh_post_run(vh_post_t *p);
void vh_post_print(const vh_post_t *p);
const char *vh_result_name(vh_result_t r);
/* W5500: init 10 MHz, reset, VERSIONR, írás-visszaolvasás (SHAR), link; note: magyar magyarázat */
vh_result_t vh_w5500_probe(uint8_t *version, char *note, size_t len);
/* CAN self-test: n keret ki, és vissza a transceiveren át; visszaadja a visszajöttek számát (−1: init hiba).
 * Utána a CAN le van állítva. */
int vh_can_selftest(int n, uint32_t bitrate, vh_can_status_t *st);

#ifdef __cplusplus
}
#endif

#endif /* VH_H */
