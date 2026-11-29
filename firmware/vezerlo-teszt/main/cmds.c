/* Vezérlő v1 – élesztő firmware: konzolparancsok (help: a lista) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_chip_info.h"
#include "esp_console.h"
#include "esp_flash.h"
#include "esp_heap_caps.h"
#include "esp_idf_version.h"
#include "esp_system.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "vh.h"

static uint32_t s_bitrate = MP_BITRATE;

static bool is(const char *a, const char *b) { return a && !strcmp(a, b); }
static long num(const char *s, long def) { return s ? strtol(s, NULL, 0) : def; }
static uint32_t now_ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

/* ---- info, post, reboot ---- */

static int cmd_info(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    esp_chip_info_t ci;
    esp_chip_info(&ci);
    uint32_t fl = 0;
    esp_flash_get_physical_size(NULL, &fl);
    static const char *const rr[] = {"?", "bekapcsolás", "külső", "szoftver", "pánik", "IWDT", "TWDT", "WDT",
                                     "deep sleep", "brownout", "SDIO", "USB", "JTAG", "eFuse", "táp-glitch", "CPU-lock"};
    esp_reset_reason_t r = esp_reset_reason();
    printf("ESP32-C6 rev %d.%d, %d mag, flash %lu MB, szabad heap %lu B, IDF %s\n", ci.revision / 100, ci.revision % 100,
           ci.cores, (unsigned long)(fl >> 20), (unsigned long)esp_get_free_heap_size(), esp_get_idf_version());
    printf("reset oka: %s, fut: %lu s\n", (unsigned)r < 16 ? rr[r] : "?", (unsigned long)(now_ms() / 1000));
    return 0;
}

static int cmd_post(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    vh_post_t p;
    vh_result_t r = vh_post_run(&p);
    vh_post_print(&p);
    printf("összesen: %s\n", vh_result_name(r));
    return 0;
}

static int cmd_reboot(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    esp_restart();
    return 0;
}

/* ---- ADC ---- */

static int cmd_adc(int argc, char **argv)
{
    int n = (int)num(argc > 1 ? argv[1] : NULL, 1);
    for (int i = 0; i < n; i++) {
        int m6v, r6v, m12v, r12v, m6b, r6b, m12b, r12b;
        vh_adc_read(VH_ADC_VIN, VH_ATTEN_6DB, &m6v, &r6v);
        vh_adc_read(VH_ADC_VIN, VH_ATTEN_12DB, &m12v, &r12v);
        vh_adc_read(VH_ADC_VBUS, VH_ATTEN_6DB, &m6b, &r6b);
        vh_adc_read(VH_ADC_VBUS, VH_ATTEN_12DB, &m12b, &r12b);
        printf("VIN : láb 6 dB %4d mV (raw %4d) | 12 dB %4d mV (raw %4d) → %6.2f V\n", m6v, r6v, m12v, r12v,
               m12v * (double)VH_VIN_DIV_NUM / VH_VIN_DIV_DEN / 1000.0);
        printf("VBUS: láb 6 dB %4d mV (raw %4d) | 12 dB %4d mV (raw %4d) → %6.2f V\n", m6b, r6b, m12b, r12b,
               m12b * (double)VH_VBUS_DIV_NUM / VH_VBUS_DIV_DEN / 1000.0);
        if (i + 1 < n) vTaskDelay(pdMS_TO_TICKS(500));
    }
    return 0;
}

/* ---- V_BUS ---- */

static void vbus_show(void)
{
    printf("V_BUS %s, mért %.2f V, FLT %s\n", vh_vbus_is_on() ? "BE" : "KI", vh_vbus_mv() / 1000.0,
           vh_vbus_fault() ? "HIBA (alacsony)" : "rendben");
}

static int cmd_vbus(int argc, char **argv)
{
    const char *a = argc > 1 ? argv[1] : NULL;
    if (is(a, "on")) vh_vbus_set(true);
    else if (is(a, "off")) vh_vbus_set(false);
    else if (is(a, "cycle")) {
        vh_vbus_set(false);
        vTaskDelay(pdMS_TO_TICKS(20));
        printf("KI után 20 ms: %.2f V\n", vh_vbus_mv() / 1000.0);
        vTaskDelay(pdMS_TO_TICKS(480));
        vh_vbus_set(true);
        uint32_t t0 = now_ms();
        int mv = 0;
        while (now_ms() - t0 < 50 && (mv = vh_vbus_mv()) < 4500) {
        }
        printf("BE után %lu ms-ra %.2f V (dV/dt: ~2,7 ms kell)\n", (unsigned long)(now_ms() - t0), mv / 1000.0);
    } else if (a) {
        printf("vbus [on|off|cycle]\n");
        return 1;
    }
    vTaskDelay(pdMS_TO_TICKS(20));
    vbus_show();
    return 0;
}

/* ---- RGB LED ---- */

static int cmd_led(int argc, char **argv)
{
    if (argc == 4) {
        vh_rgb_set((uint8_t)num(argv[1], 0), (uint8_t)num(argv[2], 0), (uint8_t)num(argv[3], 0));
    } else if (argc == 2 && is(argv[1], "off")) {
        vh_rgb_set(0, 0, 0);
    } else if (argc == 2 && is(argv[1], "test")) {
        static const uint8_t c[][3] = {{60, 0, 0}, {0, 60, 0}, {0, 0, 60}, {40, 40, 40}, {0, 0, 0}};
        static const char *const n[] = {"piros", "zöld", "kék", "fehér", "ki"};
        for (int i = 0; i < 5; i++) {
            printf("%s\n", n[i]);
            vh_rgb_set(c[i][0], c[i][1], c[i][2]);
            vTaskDelay(pdMS_TO_TICKS(700));
        }
    } else {
        printf("led <r> <g> <b> (0–255) | led off | led test\n");
        return 1;
    }
    return 0;
}

/* ---- bemenetek ---- */

static void pins_line(void)
{
    printf("BOOT %s · VBUS_FAULT %d · W5500_INT %d · LORA_BUSY %d · LORA_DIO1 %d · EXP_GPIO5 %d · CAN_RX %d\n",
           vh_boot_pressed() ? "LE" : "fel", gpio_get_level(VH_PIN_VBUS_FAULT), gpio_get_level(VH_PIN_W5500_INT),
           gpio_get_level(VH_PIN_LORA_BUSY), gpio_get_level(VH_PIN_LORA_DIO1), gpio_get_level(VH_PIN_EXP_GPIO5),
           gpio_get_level(VH_PIN_CAN_RX));
}

static int cmd_pins(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    pins_line();
    return 0;
}

static int cmd_btn(int argc, char **argv)
{
    int secs = (int)num(argc > 1 ? argv[1] : NULL, 10);
    printf("BOOT gomb figyelése %d s-ig…\n", secs);
    bool last = vh_boot_pressed();
    int presses = 0;
    uint32_t t0 = now_ms(), tp = 0;
    while (now_ms() - t0 < (uint32_t)secs * 1000u) {
        bool b = vh_boot_pressed();
        if (b != last) {
            if (b) {
                presses++;
                tp = now_ms();
                printf("  LE\n");
            } else {
                printf("  fel (%lu ms)\n", (unsigned long)(now_ms() - tp));
            }
            last = b;
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    printf("%d lenyomás\n", presses);
    return 0;
}

/* ---- W5500 ---- */

static int cmd_w5500(int argc, char **argv)
{
    const char *a = argc > 1 ? argv[1] : NULL;
    if (is(a, "speed")) {
        long mhz = num(argc > 2 ? argv[2] : NULL, 10);
        if (vh_w5500_init((uint32_t)mhz * 1000000u) != ESP_OK) {
            printf("SPI-init hiba\n");
            return 1;
        }
        int ok = 0;
        for (int i = 0; i < 1000; i++) {
            uint8_t v = 0;
            vh_w5500_read(VH_W5500_VERSIONR, 0, &v, 1);
            ok += v == VH_W5500_VERSION;
        }
        printf("%ld MHz: %d/1000 olvasás jó\n", mhz, ok);
        return ok == 1000 ? 0 : 1;
    }
    if (is(a, "raw")) {
        /* VERSIONR olvasása, a teljes átvitel bájtjai: belső felhúzással / lehúzással / nélküle, RSTn BE / KI */
        if (vh_w5500_init(1000000) != ESP_OK) {
            printf("SPI-init hiba\n");
            return 1;
        }
        static const char *const pn[] = {"lehúzás", "nincs", "felhúzás"};
        for (int rst = 0; rst < 2; rst++) {
            vh_w5500_hold_reset(rst == 1);
            vTaskDelay(pdMS_TO_TICKS(rst ? 2 : 20));
            for (int pull = -1; pull <= 1; pull++) {
                vh_w5500_miso_pull(pull);
                uint8_t tx[6] = {0x00, 0x39, 0x00, 0, 0, 0}, rx[6] = {0};
                vh_w5500_raw(tx, rx, 6);
                printf("RSTn %s, MISO %-8s: %02X %02X %02X | %02X %02X %02X  MISO most %d\n", rst ? "alacsony" : "magas",
                       pn[pull + 1], rx[0], rx[1], rx[2], rx[3], rx[4], rx[5], gpio_get_level(VH_PIN_W5500_MISO));
            }
        }
        vh_w5500_miso_pull(0);
        vh_w5500_hold_reset(false);
        vTaskDelay(pdMS_TO_TICKS(10));
        printf("(működő W5500-nál RSTn magasan a 4. bájt 04; resetben a MISO nagyimpedanciás → a húzást követi)\n");
        return 0;
    }
    if (is(a, "watch")) {
        /* VERSIONR folyamatosan (10/s) – javítás / megérintés közben látszik, mikor indul el a W5500 */
        int secs = (int)num(argc > 2 ? argv[2] : NULL, 30);
        if (vh_w5500_init(10000000) != ESP_OK) return 1;
        printf("VERSIONR figyelése %d s-ig (0x04 = működik)…\n", secs);
        int last = -1, good = 0, n = 0;
        uint32_t t0 = now_ms();
        while (now_ms() - t0 < (uint32_t)secs * 1000u) {
            uint8_t v = 0;
            vh_w5500_read(VH_W5500_VERSIONR, 0, &v, 1);
            n++;
            good += v == VH_W5500_VERSION;
            if (v != last) printf("  %5lu ms: 0x%02X\n", (unsigned long)(now_ms() - t0), v);
            last = v;
            vTaskDelay(pdMS_TO_TICKS(100));
        }
        printf("%d/%d olvasás 0x04\n", good, n);
        return 0;
    }
    if (is(a, "pin")) {
        /* SPI nélkül: CS kézzel, felhúzás a MISO-n – hajtja-e a W5500 a MISO-t kiválasztva */
        vh_w5500_deinit();
        gpio_config_t o = {.pin_bit_mask = (1ULL << VH_PIN_W5500_CS) | (1ULL << VH_PIN_W5500_SCLK) | (1ULL << VH_PIN_W5500_MOSI),
                           .mode = GPIO_MODE_OUTPUT};
        gpio_config(&o);
        gpio_config_t i = {.pin_bit_mask = 1ULL << VH_PIN_W5500_MISO, .mode = GPIO_MODE_INPUT};
        gpio_config(&i);
        gpio_set_level(VH_PIN_W5500_SCLK, 0);
        gpio_set_level(VH_PIN_W5500_MOSI, 0);
        for (int rst = 0; rst < 2; rst++) {
            vh_w5500_hold_reset(rst == 1);
            vTaskDelay(pdMS_TO_TICKS(5));
            for (int pull = 1; pull >= -1; pull -= 2) {
                vh_w5500_miso_pull(pull);
                gpio_set_level(VH_PIN_W5500_CS, 1);
                esp_rom_delay_us(50);
                int hi = gpio_get_level(VH_PIN_W5500_MISO);
                gpio_set_level(VH_PIN_W5500_CS, 0);
                esp_rom_delay_us(50);
                int lo = gpio_get_level(VH_PIN_W5500_MISO);
                int clk = 0;
                for (int k = 0; k < 24; k++) { /* 24 órajel (cím + vezérlő bájt), utána mit ad */
                    gpio_set_level(VH_PIN_W5500_SCLK, 1);
                    esp_rom_delay_us(5);
                    gpio_set_level(VH_PIN_W5500_SCLK, 0);
                    esp_rom_delay_us(5);
                }
                clk = gpio_get_level(VH_PIN_W5500_MISO);
                gpio_set_level(VH_PIN_W5500_CS, 1);
                printf("RSTn %-8s %-9s: MISO  CS magas %d · CS alacsony %d · 24 órajel után %d\n",
                       rst ? "alacsony" : "magas", pull > 0 ? "felhúzás" : "lehúzás", hi, lo, clk);
            }
        }
        vh_w5500_miso_pull(0);
        vh_w5500_hold_reset(false);
        printf("(CS alacsonyan felhúzással is 0 → a W5500 hajtja alacsonyra; mindkét húzást követi → nem hajtja)\n");
        printf("(az SPI-lábak most GPIO-k – a további SPI-tesztekhez: reboot)\n");
        return 0;
    }
    if (is(a, "dump")) {
        uint8_t b[32];
        if (vh_w5500_read(0x0000, 0, b, 32) != ESP_OK && vh_w5500_init(10000000) == ESP_OK) vh_w5500_read(0, 0, b, 32);
        printf("közös regiszterek 0x00–0x1F:\n");
        for (int i = 0; i < 32; i++) printf("%02X%s", b[i], (i % 16 == 15) ? "\n" : " ");
        uint8_t phy = 0;
        vh_w5500_read(VH_W5500_PHYCFGR, 0, &phy, 1);
        printf("PHYCFGR 0x%02X: link %s, %s, %s duplex\n", phy, (phy & 1) ? "FENT" : "nincs",
               (phy & 2) ? "100 Mbit" : "10 Mbit", (phy & 4) ? "teljes" : "fél");
        return 0;
    }
    uint8_t v = 0;
    char note[96];
    vh_result_t r = vh_w5500_probe(&v, note, sizeof note);
    printf("%s  %s · INTn %d\n", vh_result_name(r), note, gpio_get_level(VH_PIN_W5500_INT));
    return r == VH_OK ? 0 : 1;
}

/* ---- CAN ---- */

static const char *func_name(const mp_frame_t *f)
{
    if (f->ext) return (f->id & 0x10000000u) ? "ASSIGN" : "HELLO";
    static const char *const n[16] = {"NMT", "EMCY", "?", "TPDO1", "RPDO1", "TPDO2", "RPDO2", "?",
                                      "?",   "?",    "?", "SDO-válasz", "SDO-kérés", "?", "HB", "?"};
    if (f->id == 0) return "NMT";
    return n[MP_ID_FUNC(f->id)];
}

static void print_frame(const mp_frame_t *f, uint32_t t0)
{
    printf("%7lu  %s%08lX  [%u]", (unsigned long)(now_ms() - t0), f->ext ? "x" : " ", (unsigned long)f->id, f->len);
    for (int i = 0; i < f->len; i++) printf(" %02X", f->data[i]);
    for (int i = f->len; i < 8; i++) printf("   ");
    if (f->ext)
        printf("  %s\n", func_name(f));
    else
        printf("  %s node %u\n", func_name(f), MP_ID_NODE(f->id));
}

static void status_line(void)
{
    vh_can_status_t s;
    vh_can_get_status(&s);
    printf("CAN %s, %lu bit/s, %s · TEC %u REC %u · adás %lu ok / %lu hiba · vétel %lu (%lu elvesztve)\n",
           s.running ? (s.mode == VH_CAN_SELFTEST ? "self-test" : s.mode == VH_CAN_LISTEN ? "listen" : "normál")
                     : "leállítva",
           (unsigned long)s.bitrate, vh_can_state_name(s.state), s.tec, s.rec, (unsigned long)s.tx_ok,
           (unsigned long)s.tx_fail, (unsigned long)s.rx, (unsigned long)s.rx_dropped);
    if (s.bus_errors)
        printf("    buszhibák %lu: bit %lu, stuff %lu, form %lu, ack %lu, arb %lu\n", (unsigned long)s.bus_errors,
               (unsigned long)s.err_bit, (unsigned long)s.err_stuff, (unsigned long)s.err_form, (unsigned long)s.err_ack,
               (unsigned long)s.err_arb);
}

static bool ensure_normal(bool listen)
{
    vh_can_status_t s;
    vh_can_get_status(&s);
    vh_can_mode_t want = listen ? VH_CAN_LISTEN : VH_CAN_NORMAL;
    if (s.running && s.mode == want && s.bitrate == s_bitrate) return true;
    esp_err_t e = vh_can_start(want, s_bitrate);
    if (e != ESP_OK) printf("TWAI-indítás hiba: %s\n", esp_err_to_name(e));
    return e == ESP_OK;
}

static int cmd_can(int argc, char **argv)
{
    const char *a = argc > 1 ? argv[1] : NULL;
    if (is(a, "self")) {
        int n = (int)num(argc > 2 ? argv[2] : NULL, 100);
        vh_can_status_t s;
        int back = vh_can_selftest(n, s_bitrate, &s);
        printf("self-test %lu bit/s: %d/%d keret vissza · %s · buszhibák %lu (bit %lu, stuff %lu, form %lu) · CAN_RX %d\n",
               (unsigned long)s_bitrate, back, n, vh_can_state_name(s.state), (unsigned long)s.bus_errors,
               (unsigned long)s.err_bit, (unsigned long)s.err_stuff, (unsigned long)s.err_form,
               gpio_get_level(VH_PIN_CAN_RX));
        if (back != n)
            printf("  → ellenőrizd: JP2 = 5V és JP3 = 3V3 forrasztva (a TCAN1044 tápja), STB (8) a GND-n, "
                   "GPIO18/19, JP1 lezárás\n");
        return back == n ? 0 : 1;
    }
    if (is(a, "bitrate")) {
        if (argc > 2) s_bitrate = (uint32_t)num(argv[2], MP_BITRATE);
        printf("bitráta: %lu bit/s (a következő indításkor él)\n", (unsigned long)s_bitrate);
        vh_can_stop();
        return 0;
    }
    if (is(a, "status")) {
        status_line();
        return 0;
    }
    if (is(a, "stop")) {
        vh_can_stop();
        return 0;
    }
    if (is(a, "recover")) {
        printf("%s\n", esp_err_to_name(vh_can_recover()));
        return 0;
    }
    if (is(a, "dump") || is(a, "hb")) {
        bool hb = is(a, "hb");
        int secs = (int)num(argc > 2 ? argv[2] : NULL, 10);
        bool listen = argc > 3 && is(argv[3], "listen");
        if (!ensure_normal(listen)) return 1;
        printf("%s %d s-ig%s… (idő ms, azonosító, hossz, adat)\n", hb ? "vezérlő-heartbeat (0x700) + figyelés" : "figyelés",
               secs, listen ? " (listen-only)" : "");
        uint32_t t0 = now_ms(), next_hb = t0;
        int n = 0;
        while (now_ms() - t0 < (uint32_t)secs * 1000u) {
            if (hb && (int32_t)(now_ms() - next_hb) >= 0) {
                mp_frame_t f;
                mp_make_hb(&f, 0, MP_STATE_OPERATIONAL, 0);
                vh_can_send(&f, 10);
                next_hb += MP_HB_PERIOD_MS;
            }
            mp_frame_t f;
            if (vh_can_recv(&f, 20)) {
                print_frame(&f, t0);
                n++;
            }
        }
        printf("%d keret\n", n);
        status_line();
        return 0;
    }
    if (is(a, "send") && argc > 2) {
        mp_frame_t f = {0};
        char *end = NULL;
        f.id = (uint32_t)strtoul(argv[2], &end, 16);
        f.ext = end && (*end == 'x' || *end == 'X');
        for (int i = 3; i < argc && f.len < 8; i++) f.data[f.len++] = (uint8_t)strtoul(argv[i], NULL, 16);
        if (!ensure_normal(false)) return 1;
        vh_can_status_t before;
        vh_can_get_status(&before);
        esp_err_t e = vh_can_send(&f, 50);
        vTaskDelay(pdMS_TO_TICKS(30));
        vh_can_status_t s;
        vh_can_get_status(&s);
        printf("küldés %s: %s\n", esp_err_to_name(e),
               s.tx_ok > before.tx_ok     ? "nyugtázva (van másik node)"
               : s.err_ack > before.err_ack ? "NINCS nyugta (nincs más node a buszon?)"
                                            : "nem ment ki");
        status_line();
        return 0;
    }
    printf("can self [n] | can dump [s] [listen] | can hb [s] | can send <id hex>[x] [bájtok hex…] |\n"
           "can status | can stop | can recover | can bitrate [bit/s]\n");
    return 1;
}

void cmds_register(void)
{
    const esp_console_cmd_t cmds[] = {
        {.command = "info", .help = "chip, flash, heap, reset oka", .func = cmd_info},
        {.command = "post", .help = "önteszt újra", .func = cmd_post},
        {.command = "adc", .help = "VIN és V_BUS mérése 6 és 12 dB-lel [ismétlés]", .func = cmd_adc},
        {.command = "vbus", .help = "V_BUS-kapcsoló: vbus [on|off|cycle]", .func = cmd_vbus},
        {.command = "led", .help = "RGB LED: led <r> <g> <b> | off | test", .func = cmd_led},
        {.command = "btn", .help = "BOOT gomb figyelése [s]", .func = cmd_btn},
        {.command = "pins", .help = "bemeneti lábak szintje", .func = cmd_pins},
        {.command = "w5500", .help = "W5500: próba | watch [s] | raw | pin | dump | speed <MHz>", .func = cmd_w5500},
        {.command = "can", .help = "CAN: self | dump | hb | send | status | stop | recover | bitrate", .func = cmd_can},
        {.command = "reboot", .help = "újraindítás", .func = cmd_reboot},
    };
    for (size_t i = 0; i < sizeof cmds / sizeof cmds[0]; i++) ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));
}
