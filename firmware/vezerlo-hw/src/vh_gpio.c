/* Vezérlő – V_BUS-kapcsoló (GPIO20), eFuse-hiba (GPIO21), BOOT gomb (GPIO9), LoRa CS (GPIO22) */
#include "vh.h"

static bool s_vbus_on = true;

void vh_gpio_init(void)
{
    /* V_BUS: a hardver alapból BE (az eFuse EN-je a +5V-ról). Magas szint → a D9 zár → BE marad. */
    gpio_set_level(VH_PIN_VBUS_EN, 1);
    gpio_config_t out = {
        .pin_bit_mask = (1ULL << VH_PIN_VBUS_EN) | (1ULL << VH_PIN_LORA_CS),
        .mode = GPIO_MODE_OUTPUT,
    };
    gpio_set_level(VH_PIN_LORA_CS, 1); /* a LoRa (ha egyszer beültetik) ne foglalja az SPI-t */
    gpio_config(&out);
    gpio_set_level(VH_PIN_VBUS_EN, 1);
    gpio_set_level(VH_PIN_LORA_CS, 1);

    /* külső felhúzások vannak (R34, R16); a nem beültetett LoRa- és bővítőlábakon belső lehúzás (ne lebegjenek) */
    gpio_config_t in = {
        .pin_bit_mask = (1ULL << VH_PIN_VBUS_FAULT) | (1ULL << VH_PIN_BOOT) | (1ULL << VH_PIN_W5500_INT),
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&in);
    gpio_config_t in_pd = {
        .pin_bit_mask = (1ULL << VH_PIN_LORA_BUSY) | (1ULL << VH_PIN_LORA_DIO1) | (1ULL << VH_PIN_EXP_GPIO5),
        .mode = GPIO_MODE_INPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
    };
    gpio_config(&in_pd);
    s_vbus_on = true;
}

void vh_vbus_set(bool on)
{
    gpio_set_level(VH_PIN_VBUS_EN, on ? 1 : 0);
    s_vbus_on = on;
}

bool vh_vbus_is_on(void) { return s_vbus_on; }
bool vh_vbus_fault(void) { return gpio_get_level(VH_PIN_VBUS_FAULT) == 0; }
bool vh_boot_pressed(void) { return gpio_get_level(VH_PIN_BOOT) == 0; }
