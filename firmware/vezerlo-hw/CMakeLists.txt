# Vezérlő v1 – hardverréteg (ESP-IDF komponens). Használat a projekt CMakeLists.txt-jében:
#   set(EXTRA_COMPONENT_DIRS ../vezerlo-hw ../modul-protokoll)
idf_component_register(SRCS "src/vh_adc.c" "src/vh_gpio.c" "src/vh_rgb.c" "src/vh_w5500.c" "src/vh_can.c" "src/vh_post.c"
                       INCLUDE_DIRS "include"
                       REQUIRES modul-protokoll esp_driver_gpio
                       PRIV_REQUIRES esp_adc esp_driver_rmt esp_driver_spi esp_driver_twai spi_flash esp_hw_support)
