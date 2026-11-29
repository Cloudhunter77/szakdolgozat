/*
 * Vezérlő – bekapcsolási önteszt (POST). A teszt-firmware minden indításkor lefuttatja; a release is (rövid
 * összefoglaló a naplóba + az RGB LED színe).
 */
#include <stdio.h>
#include <string.h>

#include "esp_flash.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "vh.h"

const char *vh_result_name(vh_result_t r)
{
    switch (r) {
    case VH_OK: return "OK";
    case VH_WARN: return "FIGY";
    case VH_FAIL: return "HIBA";
    default: return "-";
    }
}

static vh_result_t worst(vh_result_t a, vh_result_t b)
{
    if (a == VH_SKIP) return b;
    if (b == VH_SKIP) return a;
    return a > b ? a : b;
}

vh_result_t vh_w5500_probe(uint8_t *version, char *note, size_t len)
{
    if (vh_w5500_init(10000000) != ESP_OK) {
        snprintf(note, len, "SPI-init hiba");
        return VH_FAIL;
    }
    vh_w5500_reset();
    uint8_t v = 0;
    vh_w5500_read(VH_W5500_VERSIONR, 0, &v, 1);
    *version = v;
    if (v != VH_W5500_VERSION) {
        snprintf(note, len, v == 0x00   ? "VERSIONR=0x00: MISO alacsony? táp, kvarc (Y1), RSTn?"
                            : v == 0xFF ? "VERSIONR=0xFF: MISO lebeg? CS, SCLK, forrasztás"
                                        : "VERSIONR=0x%02X (0x04 kell): SPI-zaj?",
                 v);
        return VH_FAIL;
    }
    /* írás + visszaolvasás (MOSI) a MAC-cím regiszterén; utána vissza nullára */
    const uint8_t pat[6] = {0xA5, 0x5A, 0x00, 0xFF, 0x12, 0x34};
    uint8_t back[6] = {0}, zero[6] = {0};
    vh_w5500_write(VH_W5500_SHAR, 0, pat, 6);
    vh_w5500_read(VH_W5500_SHAR, 0, back, 6);
    vh_w5500_write(VH_W5500_SHAR, 0, zero, 6);
    if (memcmp(pat, back, 6)) {
        snprintf(note, len, "írás-visszaolvasás hibás (%02X %02X %02X…): MOSI?", back[0], back[1], back[2]);
        return VH_FAIL;
    }
    uint8_t phy = 0;
    vh_w5500_read(VH_W5500_PHYCFGR, 0, &phy, 1);
    snprintf(note, len, "v0x04, SPI írás/olvasás jó, link %s", (phy & 1) ? "FENT" : "nincs (MagJack/kábel)");
    return VH_OK;
}

int vh_can_selftest(int n, uint32_t bitrate, vh_can_status_t *st)
{
    if (vh_can_start(VH_CAN_SELFTEST, bitrate) != ESP_OK) return -1;
    mp_frame_t f;
    while (vh_can_recv(&f, 0)) {
    }
    int back = 0;
    for (int i = 0; i < n; i++) {
        mp_frame_t t = {.id = 0x7F0u + (uint32_t)(i & 7), .ext = false, .len = 8};
        for (int k = 0; k < 8; k++) t.data[k] = (uint8_t)(i * 8 + k) ^ 0x55;
        if (vh_can_send(&t, 50) != ESP_OK) continue;
        mp_frame_t r;
        if (vh_can_recv(&r, 20) && r.id == t.id && r.len == t.len && !memcmp(r.data, t.data, 8)) back++;
    }
    vTaskDelay(pdMS_TO_TICKS(5));
    if (st) vh_can_get_status(st);
    vh_can_stop();
    return back;
}

vh_result_t vh_post_run(vh_post_t *p)
{
    memset(p, 0, sizeof *p);
    vh_gpio_init();
    vh_adc_init();
    esp_read_mac(p->mac, ESP_MAC_BASE);

    /* táp */
    p->vin_mv = vh_vin_mv();
    p->usb_only = p->vin_mv < 3000;
    if (p->usb_only) {
        p->vin = VH_OK;
        snprintf(p->vin_note, sizeof p->vin_note, "nincs 24 V – USB-ről megy");
    } else if (p->vin_mv > 27000) {
        p->vin = VH_FAIL;
        snprintf(p->vin_note, sizeof p->vin_note, "26 V felett! (LMR33630 max. 36 V)");
    } else if (p->vin_mv < 10500) {
        p->vin = VH_WARN;
        snprintf(p->vin_note, sizeof p->vin_note, "12–26 V kell");
    } else {
        p->vin = VH_OK;
    }

    vTaskDelay(pdMS_TO_TICKS(5));
    p->vbus_mv = vh_vbus_mv();
    p->vbus_fault = vh_vbus_fault();
    if (p->vbus_fault) {
        p->vbus = VH_FAIL;
        snprintf(p->vbus_note, sizeof p->vbus_note, "eFuse-hiba (FLT): zárlat / túlterhelés a láncon?");
    } else if (p->vbus_mv < 4500 || p->vbus_mv > 5600) {
        p->vbus = p->vbus_mv < 4500 && p->usb_only ? VH_WARN : VH_FAIL;
        snprintf(p->vbus_note, sizeof p->vbus_note, "4,5–5,6 V kell");
    } else {
        p->vbus = VH_OK;
    }

    /* flash (N8: 8 MB) */
    uint32_t sz = 0;
    esp_flash_get_physical_size(NULL, &sz); /* a fejléc 4 MB-ot mond, ez a valódi */
    p->flash_bytes = sz;
    p->flash = sz >= 8u * 1024 * 1024 ? VH_OK : sz >= 4u * 1024 * 1024 ? VH_WARN : VH_FAIL;

    /* W5500 */
    p->w5500 = vh_w5500_probe(&p->w5500_version, p->w5500_note, sizeof p->w5500_note);

    /* CAN self-test */
    p->can_sent = 10;
    p->can_back = vh_can_selftest(p->can_sent, MP_BITRATE, &p->can_st);
    if (p->can_back == p->can_sent && p->can_st.bus_errors == 0) {
        p->can = VH_OK;
        snprintf(p->can_note, sizeof p->can_note, "%d/%d keret vissza a transceiveren át", p->can_back, p->can_sent);
    } else if (p->can_back < 0) {
        p->can = VH_FAIL;
        snprintf(p->can_note, sizeof p->can_note, "TWAI-init hiba");
    } else {
        p->can = VH_FAIL;
        snprintf(p->can_note, sizeof p->can_note, "%d/%d vissza, %lu buszhiba (bit %lu): TCAN tápja (JP2/JP3)? STB?",
                 p->can_back, p->can_sent, (unsigned long)p->can_st.bus_errors, (unsigned long)p->can_st.err_bit);
    }

    vh_result_t r = VH_SKIP;
    r = worst(r, p->vin);
    r = worst(r, p->vbus);
    r = worst(r, p->flash);
    r = worst(r, p->w5500);
    r = worst(r, p->can);
    return r;
}

void vh_post_print(const vh_post_t *p)
{
    printf("\n==== Vezérlő v1 – önteszt ====  MAC %02x:%02x:%02x:%02x:%02x:%02x\n", p->mac[0], p->mac[1], p->mac[2],
           p->mac[3], p->mac[4], p->mac[5]);
    printf("  %-5s VIN     %6.2f V  %s\n", vh_result_name(p->vin), p->vin_mv / 1000.0, p->vin_note);
    printf("  %-5s V_BUS   %6.2f V  %s%s\n", vh_result_name(p->vbus), p->vbus_mv / 1000.0,
           vh_vbus_is_on() ? "BE " : "KI ", p->vbus_note);
    printf("  %-5s flash   %4lu MB\n", vh_result_name(p->flash), (unsigned long)(p->flash_bytes >> 20));
    printf("  %-5s W5500   %s\n", vh_result_name(p->w5500), p->w5500_note);
    printf("  %-5s CAN     %s\n", vh_result_name(p->can), p->can_note);
    printf("==============================\n");
}
