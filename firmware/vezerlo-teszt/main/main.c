/*
 * Vezérlő v1 – élesztő firmware. Indításkor önteszt (POST), az RGB LED színe az eredmény
 * (zöld = minden OK, sárga = figyelmeztetés, piros = hiba), utána soros konzol a beépített USB-n (vezerlo> ).
 */
#include <stdio.h>

#include "esp_console.h"
#include "esp_log.h"
#include "vh.h"

void cmds_register(void);

void app_main(void)
{
    esp_log_level_set("*", ESP_LOG_WARN);
    vh_rgb_init();
    vh_rgb_set(0, 0, 40); /* kék: fut az önteszt */

    vh_post_t p;
    vh_result_t r = vh_post_run(&p);
    vh_post_print(&p);
    if (r == VH_OK)
        vh_rgb_set(0, 40, 0);
    else if (r == VH_WARN)
        vh_rgb_set(40, 25, 0);
    else
        vh_rgb_set(60, 0, 0);

    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t rc = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    rc.prompt = "vezerlo>";
    rc.max_cmdline_length = 128;
    esp_console_dev_usb_serial_jtag_config_t uc = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_usb_serial_jtag(&uc, &rc, &repl));
    esp_console_register_help_command();
    cmds_register();
    printf("Parancsok: help  (pl. adc, vbus off, led 0 0 50, w5500, can self, can dump 10)\n");
    ESP_ERROR_CHECK(esp_console_start_repl(repl));
}
