# Modul-firmware hardverfüggetlen magja – ESP-IDF komponensként is (a vezérlő virtuális modulja, vezerlo-c6 `sim`).
# A valódi modulokon (STM32, #35) a CubeIDE-projekt fordítja ugyanezeket a fájlokat.
if(ESP_PLATFORM)
    idf_component_register(SRCS "core/led_engine.c" "core/led_app.c" "core/relay_engine.c" "core/relay_app.c"
                                "core/input_engine.c" "core/input_app.c"
                           INCLUDE_DIRS "core"
                           REQUIRES modul-protokoll)
endif()
