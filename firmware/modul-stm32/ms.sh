#!/usr/bin/env bash
# Modulmag (STM32L433) – a modulok firmware-e.  Használat:  bash ms.sh <parancs>
#   build     fordítás (arm-none-eabi-gcc + cmake + ninja) → build/{led,rele,bemeneti}_modul.bin
#   probe     az ST-Link és a csatlakoztatott MCU (SWD) lekérdezése
#   flash <led|rele|bemeneti>   feltöltés ST-Linkkel (SWD: J1), utána újraindítás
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
    case "$2" in led|rele|bemeneti) BIN="build/$2_modul.bin" ;;
      *) echo "Melyik modul? bash ms.sh flash led|rele|bemeneti"; exit 1 ;; esac
    [ -f "$BIN" ] || { echo "Előbb: bash ms.sh build"; exit 1; }
    # Csak STM32L43x/L44x-re (chipid 0x435) – a Nucleo ST-Linkje a CN2 jumpereivel a saját MCU-ját látja
    CHIP="$(st-info --chipid --connect-under-reset 2>/dev/null | tr -d '[:space:]')"
    [ "$CHIP" = "0x0435" ] || [ "$CHIP" = "0x435" ] || {
      echo "Nem a modul MCU-ja (chipid: ${CHIP:-nincs}, várt: 0x435 = STM32L43x). Nucleón: a CN2 két jumperét le kell venni."
      exit 1; }
    st-flash --connect-under-reset --reset write "$BIN" 0x08000000 ;;
  uart)
    PORT="${2:-$(ls /dev/ttyUSB* 2>/dev/null | head -1)}"
    [ -n "$PORT" ] || { echo "Nincs USB-UART (/dev/ttyUSB*)"; exit 1; }
    stty -F "$PORT" 115200 raw -echo && cat "$PORT" ;;
  clean) rm -rf build ;;
  *) sed -n '2,8p' "$0" ;;
esac
