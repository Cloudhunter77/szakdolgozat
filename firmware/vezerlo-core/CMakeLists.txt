# Vezérlő-mag – ESP-IDF komponensként (#36): a matter-c6 projektben
#   set(EXTRA_COMPONENT_DIRS ../../modul-protokoll ../../vezerlo-core)   és   REQUIRES vezerlo-core
idf_component_register(SRCS "src/vz_color.c" "src/vz_config.c" "src/vz_bridge.c" "src/vz_input.c"
                       INCLUDE_DIRS "include"
                       REQUIRES modul-protokoll)
