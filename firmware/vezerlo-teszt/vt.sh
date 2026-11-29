#!/usr/bin/env bash
# Vezérlő v1 – élesztő firmware.  Használat:  bash vt.sh <parancs>
#   build            fordítás (~1 perc; első alkalommal pár perc)
#   flash            feltöltés a beépített USB-n
#   run [parancs…]   újraindítás + önteszt + konzolparancsok, pl.:  bash vt.sh run adc "can self"
#   monitor          interaktív konzol (a SAJÁT terminálodban; kilépés: Ctrl+])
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
  run)     idf_env; need_port; shift; python "$ROOT/tools/vt_konzol.py" "$PORT" "$@" ;;
  monitor) idf_env; need_port; idf.py -p "$PORT" monitor ;;
  clean)   idf_env; idf.py fullclean; rm -f sdkconfig ;;
  *) sed -n '2,8p' "$0" ;;
esac
