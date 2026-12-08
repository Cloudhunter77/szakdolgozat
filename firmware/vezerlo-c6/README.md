# Vezérlő v1 – Matter-híd (F1, #36)

ESP-IDF v5.5.5 + esp_matter ~1.5, ESP32-C6, **Matter over Thread**. A vezérlő egy Matter-híd: Aggregator, alatta
a modulok lámpái, reléi és bemenetei bridged endpointként (D21). A CCT-demó (`../matter-c6`) érintetlen.

```bash
bash vc.sh build                 # első alkalommal 15–30 perc
bash vc.sh erase                 # csak először (más firmware után): más a partíciós tábla
bash vc.sh flash
bash vc.sh run "sim led" list    # újraindít, boot log, konzolparancsok (nem interaktív)
bash vc.sh monitor               # interaktív konzol a saját terminálban (Ctrl+])
```

Párosítás a HA-ba: mint a `matter-c6`-nál (teszt-VID/PID, QR `MT:Y.K9042C00KA0648G00`, kód `3497-011-2332`).

## Flash-kiosztás (8 MB, D137)

| Partíció | Cím | Méret | |
|---|---|---|---|
| `nvs` | 0x10000 | 48 KB | Matter, Thread, endpointok (`vz_ep`), beállítások |
| `ota_0` / `ota_1` | 0x20000 / 0x320000 | 3–3 MB | a firmware (frissítés OTA-val) |
| `modfw` | 0x620000 | 1,75 MB | a modulok firmware-képei a CAN-bootloaderhez (#37) |
| `fctry` | 0x7E0000 | 24 KB | gyári adatok (most nincs használatban) |

Az eleje a korábbi 4 MB-os kiosztással azonos, ezért az átállás nem igényelt flash-törlést.

## Felépítés

| Fájl | |
|---|---|
| `main/app_main.cpp` | önteszt, Matter-node, Thread, indítás, RGB állapot-LED, HA-elérhetőség figyelése (D132) |
| `main/matter_bridge.cpp` | endpointok a modulok beállítása szerint; Matter-attribútum → modul; modul → Matter |
| `main/vzt.c` | a modulbusz feladata: TWAI ↔ `vz_bridge` (vezerlo-core), NVS, virtuális modulok |
| `main/console.cpp` | konzolparancsok a CHIP shellben |
| `../vezerlo-hw` | a lap hardverrétege (ADC, V_BUS, RGB, CAN, önteszt) |
| `../vezerlo-core`, `../modul-protokoll` | színkeverés, beállítás, gesztusok, helyi szabályok; a busz protokollja |
| `../modul-fw` | a modulok logikája – itt a **virtuális LED-modulhoz** |

Szálak: a `vz_bridge`-hez csak a `vzt` feladat nyúl. A Matter-szál a parancsokat egy sorba teszi (sosem vár), a
`vzt` a Matter-oldalt a CHIP-zárral frissíti.

## Endpointok

| Modul | Beállítás | Matter-eszköztípus |
|---|---|---|
| LED | `mono:N` | Dimmable Light |
| LED | `cct:N-M@meleg/hideg` | Color Temperature Light (a tartomány a beállításból) |
| LED | `rgb:N-M` | Extended Color Light (HS + XY + CT) |
| relé | – | relénként On/Off Plug-in Unit (F1; a redőny F2) |
| bemeneti | `btn:N` / `switch:N` | Generic Switch (rövid / hosszú / többszörös nyomás; latching) |
| bemeneti | `door:N` / `pir:N` | Contact Sensor / Occupancy Sensor |

Az endpoint ↔ (UID32, fajta, sorszám) hozzárendelés az NVS-ben van (`vz_ep`), így újraindítás után ugyanaz az
endpoint-szám jön vissza, és új modulhoz nem kell újrapárosítani. Amíg a modul nem jelentkezik: Reachable = hamis.
A modul (újra)indulásakor a vezérlő a beállítást, majd a Matter-attribútumokban tárolt utolsó állapotot küldi (D22).

## Konzol

| Parancs | |
|---|---|
| `list` | modulok (node, UID32, típus, állapot, beállítás) és endpointok |
| `cfg <node> [szöveg]` | beállítás, pl. `cfg 5 cct:1-2@3000/6000 rgb:3-5` (üresen: kiírja) |
| `rules [szöveg]` · `rules -` | helyi szabályok (D132), pl. `3.0:short=toggle:5.1` |
| `forget <node>` | a modul endpointjai és beállítása törlődik |
| `sim led` · `sim` · `sim clear` · `sim quiet\|verbose` | virtuális LED-modul felvétele / a kimenetei / mind törlése (újraindít) |
| `ha on\|off` | a HA-elérhetőség kézi felülírása (a helyi szabályok kipróbálásához) |
| `diag` · `vbus on\|off` | táp, CAN-állapot, szabad RAM; a lánc tápja |
| `matter esp attribute set <ep> <klaszter> <attr> <érték>` | Matter-attribútum írása, mintha a HA küldené (hexában), pl. `… set 0x0005 0x0006 0x0000 1` = az 5-ös lámpa BE, `… 0x0007 0x0008 0x0000 127` = a 7-es szintje 127 |
| `matter …` | a CHIP shell (pl. `matter onboardingcodes ble`, `matter esp diagnostics …`) |

## Virtuális LED-modul (modul és CAN nélkül)

`sim led` → a C6-on elindul a LED-modul firmware-logikája (`modul-fw/core/led_app`), egy belső „buszon”: a vezérlő
ugyanúgy osztja ki a címét, küldi le a beállítását és a parancsokat, mint egy valódi modulnak. Alapbeállítása
`cct:1-2@2700/6500 rgb:3-5 mono:6` → a HA-ban három lámpa jelenik meg. A konzol kiírja a csatornák érzeti értékét,
amikor változnak. Újraindítás után is megmarad (NVS).

## Mérve (2026-11-29, vezérlő #1, USB-ről, CAN-busz nélkül)

- Indulás → konzol ~2 s; a virtuális modul ~0,3 s alatt kap címet és beállítást, az endpointok létrejönnek.
- Újraindítás után ugyanazok az endpoint-számok (a `resume` az `esp_matter::start` után), és a modul a Matterben
  tárolt állapotot kapja vissza (D22): BE / szint / szín.
- RAM (párosítás előtt): 3 endpointtal ~169 KB szabad, 6-tal ~153 KB → **~5 KB / endpoint**. A 21 bridged
  endpoint felső korlátnál ~60 KB maradna; a párosítás és a HA-előfizetések még foglalnak → mérni kell.
- A CAN busz nélkül (JP2/JP3 nyitva) error-passive / bus-off; a firmware ettől stabil.

## HA-teszt (2026-11-30, párosítva: Google + HA fabric, Thread)

- Párosítás a HA Companion appal (Android: először a Google fabricje, utána megosztás a HA-nak). **Párosítás
  közben a soros portot nem szabad megnyitni** – a megnyitás újraindítja a C6-ot, és a félbemaradt párosítás
  után csak a Google fabricje marad („error code 1”) → `matter device factoryreset`, újra.
- A HA-ban: a híd + 3 lámpa. Be/ki, fényerő, színhőmérséklet (CCT-lámpa és RGB-lámpa), HS-szín (RGB) – a
  virtuális modul csatornái helyesen követik. A HA a sima `MoveToHueAndSaturation`-t küldi → az árnyalat a
  `CurrentHue`-ból (az `EnhancedCurrentHue` csak `EnhancedColorMode` = 3 esetén érvényes).
- Újraindítás után a HA ~6 s alatt újra feliratkozik („HA elérhető”, D132).
- RAM párosítva, 1 HA-előfizetéssel, 3 endpointtal: ~169 KB szabad, a legkevesebb ~164 KB – a párosítás alig
  foglal; a 21 endpointos felső korlátnál ~70 KB maradna.
- Parancs érkezésekor rövid, halvány kék villanás az RGB LED-en (legfeljebb 0,4 s-onként).
- A vezérlő saját RGB LED-je is lámpa a HA-ban (2-es endpoint, Extended Color Light, nem bridged – 12-06, HA-ból
  kipróbálva). Bekapcsolva a választott színt mutatja, kikapcsolva újra az állapotot (és a kék villanást).
  Konzolról: `matter esp attribute set 0x0002 0x0006 0x0000 1` (a számokat `0x`-szel kell írni, a konzol levágja az első két karaktert).

Buktatók, amiket a kód kerül: `CONFIG_FREERTOS_HZ=100` → `pdMS_TO_TICKS(5) = 0` (a `vzt` legalább 1 ticket vár);
az IDF 5.5.5 TWAI-meghajtójának adási versenyhelyzete (assert az `esp_twai_onchip.c:622`-ben) → `vezerlo-hw`:
saját adási sor, a meghajtónál egyszerre egy keret.
