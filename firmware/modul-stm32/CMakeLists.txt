# Modulmag (STM32L433RCT3) – a modulok firmware-e a hardveren (#35, #10).
#   bash ms.sh build   (vagy: cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake && ninja -C build)
# A HAL, a CMSIS, az indítókód és a linker-szkript az STM32Cube L4 csomagból (a CubeMX tölti le) – nincs a repóban.
cmake_minimum_required(VERSION 3.20)
project(modul_stm32 C ASM)

set(STM32CUBE_L4 "$ENV{HOME}/STM32Cube/Repository/STM32Cube_FW_L4_V1.18.2" CACHE PATH "STM32Cube_FW_L4 csomag")
if(NOT EXISTS "${STM32CUBE_L4}/Drivers/STM32L4xx_HAL_Driver")
  message(FATAL_ERROR "Nincs meg az STM32Cube L4 csomag: ${STM32CUBE_L4} (CubeMX → Help → Manage embedded software packages)")
endif()

set(CMAKE_C_STANDARD 11)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()
set(CMAKE_C_FLAGS_RELWITHDEBINFO "-O2 -g")

set(FW ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(HAL ${STM32CUBE_L4}/Drivers/STM32L4xx_HAL_Driver)
set(CMSIS ${STM32CUBE_L4}/Drivers/CMSIS)

# ---- HAL (csak a bekapcsolt modulok fordulnak érdemben – stm32l4xx_hal_conf.h) ----
file(GLOB HAL_SRC ${HAL}/Src/stm32l4xx_hal*.c)
list(FILTER HAL_SRC EXCLUDE REGEX "_template\\.c$")
add_library(hal STATIC
  ${HAL_SRC}
  ${CMSIS}/Device/ST/STM32L4xx/Source/Templates/system_stm32l4xx.c
)
target_compile_definitions(hal PUBLIC STM32L433xx USE_HAL_DRIVER)
target_include_directories(hal PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/inc
  ${HAL}/Inc
  ${CMSIS}/Device/ST/STM32L4xx/Include
  ${CMSIS}/Include
)
target_compile_options(hal PRIVATE -w)

# ---- a protokoll és a modulok hardverfüggetlen magja ----
add_library(mp STATIC
  ${FW}/modul-protokoll/src/mp_proto.c
  ${FW}/modul-protokoll/src/mp_node.c
  ${FW}/modul-protokoll/src/mp_led.c
  ${FW}/modul-protokoll/src/mp_relay.c
  ${FW}/modul-protokoll/src/mp_input.c
)
target_include_directories(mp PUBLIC ${FW}/modul-protokoll/include)
target_compile_options(mp PRIVATE -Wall -Wextra)

# ---- a modulmag hardverrétege (minden modulnak közös) ----
add_library(board STATIC
  board/board.c
  board/can_hw.c
  board/adc_hw.c
)
# A syscalls a programba fordul, nem a könyvtárba: a _write-ot csak a libc kéri, a könyvtár feldolgozása után –
# a statikus könyvtárból így a newlib üres (nosys) változata kerülne be, és a printf nem írna semmit.
target_sources(board INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/board/syscalls.c)
target_include_directories(board PUBLIC board)
target_link_libraries(board PUBLIC hal mp)
target_compile_options(board PRIVATE -Wall -Wextra)

# ---- a modulok: egy program modulonként (a forrásuk + a mag) → build/<név>.bin ----
function(modul NAME DIR)
  add_executable(${NAME}.elf ${ARGN} ${CMSIS}/Device/ST/STM32L4xx/Source/Templates/gcc/startup_stm32l433xx.s)
  target_include_directories(${NAME}.elf PRIVATE ${DIR} ${FW}/modul-fw/core)
  target_link_libraries(${NAME}.elf PRIVATE board m)
  target_compile_options(${NAME}.elf PRIVATE $<$<COMPILE_LANGUAGE:C>:-Wall -Wextra>)
  target_link_options(${NAME}.elf PRIVATE
    -T${STM32CUBE_L4}/Projects/NUCLEO-L433RC-P/Templates/STM32CubeIDE/STM32L433RCTX_FLASH.ld
    -Wl,-Map=${CMAKE_CURRENT_BINARY_DIR}/${NAME}.map -Wl,--print-memory-usage
  )
  add_custom_command(TARGET ${NAME}.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary ${NAME}.elf ${NAME}.bin
    COMMAND ${CMAKE_SIZE} ${NAME}.elf
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
  )
endfunction()

modul(led_modul led
  led/main.c led/led_hw.c ${FW}/modul-fw/core/led_app.c ${FW}/modul-fw/core/led_engine.c)
modul(rele_modul relay
  relay/main.c ${FW}/modul-fw/core/relay_app.c ${FW}/modul-fw/core/relay_engine.c)
modul(bemeneti_modul input
  input/main.c input/hdc3020.c ${FW}/modul-fw/core/input_app.c ${FW}/modul-fw/core/input_engine.c)
