#!/usr/bin/env bash
# Vezérlő v1 – Matter-híd (#36).  Használat:  bash vc.sh <parancs>
#   build            fordítás (első alkalommal 15–30 perc: esp_matter letöltés + CHIP fordítás)
#   flash            feltöltés a beépített USB-n
#   run [parancs…]   újraindítás + boot log + konzolparancsok, pl.:  bash vc.sh run list "sim led"
#   monitor          interaktív konzol a SAJÁT terminálodban (kilépés: Ctrl+])
#   erase            teljes flash törlés (párosítás, endpointok, beállítások – minden elvész!)
#   clean            build törlése
IDF_DIR="$HOME/esp/esp-idf-v5.5.5"
ROOT="$(cd "$(dirname "$0")" && pwd)"
PORT="${PORT:-$(ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null | head -1)}"

idf_env() {
  [ -f "$IDF_DIR/export.sh" ] || { echo "Nincs ESP-IDF: $IDF_DIR"; exit 1; }
  # shellcheck disable=SC1091
  . "$IDF_DIR/export.sh" >/dev/null || exit 1
}
need_port() { [ -n "$PORT" ] || { echo "Nincs soros port – dugd be a vezérlőt"; exit 1; }; echo "Port: $PORT"; }

cd "$ROOT" || exit 1
case "${1:-help}" in
  build)   idf_env; [ -f sdkconfig ] || idf.py set-target esp32c6 || exit 1; idf.py build ;;
  flash)   idf_env; need_port; idf.py -p "$PORT" flash ;;
  run)     idf_env; need_port; shift; python "$ROOT/../vezerlo-teszt/tools/vt_konzol.py" "$PORT" --prompt ">" --boot 25 "$@" ;;
  monitor) idf_env; need_port; idf.py -p "$PORT" monitor ;;
  erase)   idf_env; need_port; idf.py -p "$PORT" erase-flash ;;
  clean)   idf_env; idf.py fullclean; rm -f sdkconfig ;;
  *) sed -n '2,9p' "$0" ;;
esac
