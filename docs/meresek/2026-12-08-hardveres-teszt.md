# Hardveres teszt – vezérlő + LED-, relé- és bemeneti modul a CAN-on (2026-12-07–09, #36)

A dolgozat 4., 5. és 6. fejezetének frissítéséhez. Források: `docs/kontextus/NAPLO.md` (2026-12-04–08),
`docs/meresek/2026-12-08-led-modul-gate/` (szkópképek), a tager #36 jegyzetei. A szöveget Balázs írja / hagyja jóvá (D118).

## Ami elkészült és igazolva

1. **Vezérlő #1** a csatlakozókon kívül teljesen beültetve. Önteszt: VIN (USB-ről), V_BUS 5,03 V, flash 8 MB,
   **W5500 él** (VERSIONR 0x04, SPI írás/olvasás jó – link MagJack nélkül nincs), CAN-önteszt 10/10.
2. **A három modul felprogramozva** (STM32L433, Nucleo-64 ST-Link V2.1 SWD-n, a CN2 jumperei levéve;
   `firmware/modul-stm32`: `led/`, `relay/`, `input/` – a relé és a bemeneti modul hardverrétege 12-08-án készült).
   Mindhárom: a HSE (8 MHz) indul, PLL 80 MHz, a HW-ID-sáv helyes (LED 1, relé 2 = 24 V-os, bemeneti 3).
   Az L4 egy üres chip első flashelése után a ROM-bootloadert indítja (`FLASH_SR.PEMPTY`), egyszer áramtalanítani kell.
3. **CAN-on együtt:** mindhárom modul bejelentkezik (hello → node-ID), a vezérlő beállítja (`cfg`), létrejönnek a
   Matter-endpointok (LED: 3 lámpa, relé: 4 On/Off Plug-in Unit, bemeneti: gomb, ajtó, kapcsoló). Matter-parancs →
   vezérlő → CAN → modul kimenet igazolva. A busz lezárva: error-active, 0 hiba.
4. **LED-modul, 24 V, CH4 gate-jel szkóppal** (terhelés: ventilátor; részletek és képek:
   `2026-12-08-led-modul-gate/README.md`):

   | Matter-szint | Várt (CIE L*) | Mért a gate-en |
   |---|---|---|
   | 127 | 18,4 % | 18 %, tiszta négyszög, 25,0003 kHz |
   | 30 | 0,55 µs | ≈ 0,57 µs, 12 V |
   | 10 | 0,174 µs | ≈ 165 ns, csúcs ≈ 9,6 V → a FET bekapcsol |
   | 1 | 1,4 lépés (≈ 17 ns) | 10–25 ns-os impulzusok, csúcs 1,5–3,5 V → a FET csak részben nyit |

   Következtetés: a holtidő (D92) ≈ 8–10 PWM-lépés (100–125 ns) kell; a végleges érték valódi szalaggal.
   Szalag nélkül a drain RC-vel fut fel (C224 2,2 nF + R254 10 kΩ), a kitöltést a gate-en kell mérni; KI állapotban a
   drain 21,6 V (a drain-LED húzza fel).
5. **Relémodul:** Matter-parancsra a relék kattannak; a K3–K4 reteszelt pár működik (a K4 parancsára a K3 elenged).
   24 V nélkül a modul „VIN kevés” hibát jelez, 24 V-tal nem.
6. **Bemeneti modul:** fut, a HDC3020 mér (24,3 °C, 18,0 % RH, a CRC jó), a bemenetek nyitva 1-et olvasnak.
7. **Thread + Home Assistant (12-09):** a vezérlő (USB-tápról) a LED- és a relémodullal Threaden a HA-ban van: a HA
   (fabric 2) előfizetett, a vezérlő a border routeren át küldi neki a jelentéseket; a `list` szerint „a HA elérhető”,
   a LED-modul 3 lámpája és a relémodul 4 relé-endpointja elérhető. (A 12-07-i „saját partíció” állapot megszűnt.)
   A LED-modult a konzolról átállítottuk (`cct:3-4@2700/6500 cct:5-6@2700/6500`, szalag a CH3–4-en): a futás közben
   létrehozott új endpointot a HA átvette, a megszűntek eltűntek. A vezérlő a Matter-eszközöket a modulkimenet szerint
   nevezi el (»LED CH3-4 CCT (node 3)«, »relé K3 (node 4)«, »ajtó IN1 (node 5)«) – a HA-ban így jelennek meg.

## Tanulságok (6. fejezet)

- **CAN-lezárás:** lezárás nélkül egy modullal a busz véletlenül működött, a 24 V-os terhelés bekapcsolásakor már nem
  (a vezérlő: error-passive, REC 128, 0 vétel; a POST CAN 0/10). Mindkét végen 120 Ω (60 Ω) után hibátlan.
- **Polaritásvédelem:** a LED-modul tápját fordítva kötöttük be – a Q201 (N-FET a GND-ágban, D78) nem kapcsolt be,
  a modul ép maradt. A védelem hardveren igazolva.
- **Linkelés:** a statikus könyvtárból a newlib üres `_write`-ja került volna a programba (a `printf` semmit nem írt volna) –
  a `syscalls.c` a programba fordul.

## Nyitott – a dolgozat ne írja késznek

- A vezérlő Matter-állapota a relé-reteszelés / időkorlát után téves (`on_relay_status` nincs bekötve a `vezerlo-c6`-ban):
  12-09-én a HA a reteszelt K3-at és K4-et is BE-nek látja (ep 19, 20), holott egyszerre csak az egyik lehet behúzva.
- A bemeneti események Matter felé nincsenek ellenőrizve; nincs hőmérséklet-/páratartalom-endpoint.
- A vezérlő POST CAN-self-testje modullal a buszon hibát ad (a működést nem zavarja).
- Nincs mérve: fázistolás (D99), túláram-lekapcsolás (D53), blokkbiztosíték-figyelés (D65), holtidő szalaggal, tartós
  terhelés.
