# Modul-protokoll (D31, D127–D133)

A vezérlő (ESP32-C6) és a modulok (STM32L433) közös CAN-protokollja, hardverfüggetlen C99-könyvtárként.
A specifikáció: [`docs/kontextus/MODUL-PROTOKOLL.md`](../../docs/kontextus/MODUL-PROTOKOLL.md).

| Fájl | Mi |
|---|---|
| `include/mp_proto.h`, `src/mp_proto.c` | azonosítók, időzítések, keretek összeállítása és értelmezése, CRC-32 |
| `include/mp_regs.h` | regisztercímek, hibabitek, EMCY-kódok |
| `include/mp_led.h`, `src/mp_led.c` | LED-modul: regiszterek, RPDO1 / TPDO1 / TPDO2 keretei (D133) |
| `include/mp_node.h`, `src/mp_node.c` | a modul oldala: HELLO → node-ID, heartbeat, regiszterek, PDO, NMT |
| `include/mp_master.h`, `src/mp_master.c` | a vezérlő oldala: címkiosztás (NVS-callbackkel), modultábla, események, regiszterkérések |
| `test/test_main.c` | szimulált busz: 1 vezérlő + 1–8 modul, ms-os lépésekkel |

A CAN-perifériát (bxCAN / TWAI) az alkalmazás kezeli: a könyvtár csak `mp_frame_t`-t kap és ad
(`send` callback, `*_rx`, `*_tick`). Nincs dinamikus memória, nincs OS-függés.

## Teszt (Linuxon, hardver nélkül)
```bash
cd firmware/modul-protokoll
make test      # fordít (gcc, AddressSanitizer) és lefuttatja a teszteket
```
A szimulált busz a kereteket sorban kézbesíti, valódi arbitrációt és ütközést nem modellez – azt a hardveren kell
kipróbálni (több modul egyszerre bekapcsolva).

## Beépítés
- **ESP-IDF (C6):** a projekt `CMakeLists.txt`-jében `set(EXTRA_COMPONENT_DIRS ../../modul-protokoll)`, a `main`
  komponensben `REQUIRES modul-protokoll`.
- **STM32:** az `include/` az include-útvonalra, a három `src/*.c` a forrásokhoz (vagy `add_subdirectory`).
