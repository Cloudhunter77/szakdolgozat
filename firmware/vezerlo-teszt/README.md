# Vezérlő v1 – élesztő firmware

Matter nélküli ESP-IDF-projekt (v5.5.5), ~1 perces builddel. Indításkor önteszt (POST), az RGB LED mutatja az
eredményt, utána soros konzol a beépített USB-n. A hardvert kezelő kód a `../vezerlo-hw/` komponensben van –
ugyanezt használja majd a release (`vezerlo-c6`, #36), az önteszttel együtt.

```bash
bash vt.sh build                     # fordítás
bash vt.sh flash                     # feltöltés (USB-C, /dev/ttyACM0)
bash vt.sh run adc w5500 "can self"  # újraindít, önteszt, parancsok (nem interaktív)
bash vt.sh monitor                   # interaktív konzol a saját terminálban (kilépés: Ctrl+])
```

## Önteszt

| Sor | Mit néz | OK |
|---|---|---|
| VIN | GPIO0, `+24V_P` / 16 | 10,5–27 V, vagy < 3 V („USB-ről megy”) |
| V_BUS | GPIO1, `V_BUS` / 5,545, GPIO21 (FLT) | 4,5–5,6 V, FLT magas |
| flash | a valódi méret | 8 MB (N8); 4 MB → FIGY |
| W5500 | VERSIONR = 0x04, írás-visszaolvasás a SHAR-on (MOSI), PHYCFGR | a link MagJack nélkül „nincs” – ez nem hiba |
| CAN | TWAI self-test: 10 keret ki és vissza a TCAN1044AV-on át, nyugta nélkül | 10/10, 0 buszhiba |

LED: **kék** = fut az önteszt, **zöld** = minden OK, **sárga** = figyelmeztetés, **piros** = hiba.

## Konzolparancsok

| Parancs | |
|---|---|
| `info` | chip, flash, heap, a reset oka |
| `post` | önteszt újra |
| `adc [n]` | VIN és V_BUS 6 és 12 dB-es csillapítással (melyik pontosabb – a spec a 6 dB-t javasolja) |
| `vbus on\|off\|cycle` | V_BUS-kapcsoló (GPIO20); a `cycle` a felfutást is méri |
| `led <r> <g> <b>` · `led off` · `led test` | RGB LED (WS2812B, GRB) |
| `btn [s]` · `pins` | BOOT gomb, a bemeneti lábak szintje |
| `w5500` · `w5500 dump` · `w5500 speed <MHz>` | próba, közös regiszterek, SPI-sebességteszt (1000 olvasás) |
| `can self [n]` | self-test n kerettel (alap 100) |
| `can dump [s] [listen]` | a busz figyelése (a modul-protokoll szerint dekódolva) |
| `can hb [s]` | mint a dump, közben a vezérlő heartbeatje (0x700) másodpercenként |
| `can send <id>[x] [bájtok…]` | egy keret (hex; `x` = 29 bites), kiírja, jött-e nyugta |
| `can status` · `stop` · `recover` · `bitrate [bit/s]` | |

## Az első lap (2026-11-29) – várható eredmény

- Csak USB-ről megy (a Q1 nincs beültetve): VIN „USB-ről megy”, V_BUS ≈ 4,8–5,1 V.
- Az U9 (74HCT14) nincs fent, az R32 áthidalva: a GPIO8 közvetlenül hajtja a WS2812B-V5-öt.
- **A JP2/JP3 nyitott → a TCAN1044 tápja nincs bekötve → a CAN-sor HIBA lesz** (és a LED piros). A forrasztás
  után: JP2 = `5V`, JP3 = `3V3` (VEZERLO-SPEC 5. fejezet), majd `can self`.
- A MagJack nincs fent: link nem lehet.

**Eredmény (2026-11-29):** VIN 0 V (USB) ✅, V_BUS 5,08–5,11 V, FLT rendben ✅, flash 8 MB ✅, BOOT/INTn ✅.
CAN: bit-hibák → BUS-OFF (JP2/JP3 nyitott – várt). **W5500: VERSIONR = 0x00** – a CS-re hajtja a MISO-t (`w5500 pin`),
de a mag nem fut; mérve: 1V2O 1,2 V, RSTn 3,3 V, XI 0,6 V, **XO 0 V** (XO–GND MΩ, XI–XO 1,3 MΩ, a 31-es láb forrasztása
jó), Y1 = SX3B25.000F1210F30 (CL 12 pF). Következő gyanú: a W5500 GND-lábai (29!) / AVDD forrasztása; szkóp az XO-n.
Segédparancsok: `w5500 raw`, `w5500 pin`, `w5500 watch [s]`.
