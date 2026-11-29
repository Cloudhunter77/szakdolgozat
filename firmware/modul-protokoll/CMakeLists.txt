# Modul-protokoll – ESP-IDF komponensként (vezérlő, #36) vagy sima CMake-könyvtárként (pl. STM32CubeIDE/CMake, #35).
# ESP-IDF: a projekt CMakeLists.txt-jében  set(EXTRA_COMPONENT_DIRS ../../modul-protokoll)  és  REQUIRES modul-protokoll
if(ESP_PLATFORM)
    idf_component_register(SRCS "src/mp_proto.c" "src/mp_node.c" "src/mp_master.c" "src/mp_led.c" "src/mp_relay.c" "src/mp_input.c"
                           INCLUDE_DIRS "include")
else()
    cmake_minimum_required(VERSION 3.16)
    project(modul_protokoll C)
    add_library(modul_protokoll STATIC src/mp_proto.c src/mp_node.c src/mp_master.c src/mp_led.c src/mp_relay.c src/mp_input.c)
    target_include_directories(modul_protokoll PUBLIC include)
    set_property(TARGET modul_protokoll PROPERTY C_STANDARD 99)
endif()
