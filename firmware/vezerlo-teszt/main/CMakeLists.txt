idf_component_register(SRCS "main.c" "cmds.c"
                       REQUIRES vezerlo-hw modul-protokoll console esp_driver_gpio esp_timer spi_flash)
