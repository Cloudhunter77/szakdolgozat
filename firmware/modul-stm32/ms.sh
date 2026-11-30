#!/usr/bin/env bash
# Modulmag (STM32L433) – LED-modul firmware.  Használat:  bash ms.sh <parancs>
#   build     fordítás (arm-none-eabi-gcc + cmake + ninja) → build/led_modul.bin
#   probe     az ST-Link és a csatlakoztatott MCU (SWD) lekérdezése
#   flash     feltöltés ST-Linkkel (SWD: J1), utána újraindítás
#   uart [port]  a debug-kimenet (J1 UART, 115200) olvasása USB-UART átalakítóval, pl. /dev/ttyUSB0 (Ctrl+C: vége)
#   clean     a build törlése
ROOT="$(cd "$(dirname "$0")" && pwd)"
cd "$ROOT" || exit 1
case "${1:-help}" in
  build)
    command -v arm-none-eabi-gcc >/dev/null || { echo "Nincs arm-none-eabi-gcc → sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi"; exit 1; }
    [ -f build/build.ninja ] || cmake -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake -DCMAKE_EXPORT_COMPILE_COMMANDS=ON || exit 1
    ninja -C build ;;
  probe) st-info --probe ;;
  flash)
    [ -f build/led_modul.bin ] || { echo "Előbb: bash ms.sh build"; exit 1; }
    st-flash --connect-under-reset --reset write build/led_modul.bin 0x08000000 ;;
  uart)
    PORT="${2:-$(ls /dev/ttyUSB* 2>/dev/null | head -1)}"
    [ -n "$PORT" ] || { echo "Nincs USB-UART (/dev/ttyUSB*)"; exit 1; }
    stty -F "$PORT" 115200 raw -echo && cat "$PORT" ;;
  clean) rm -rf build ;;
  *) sed -n '2,8p' "$0" ;;
esac
