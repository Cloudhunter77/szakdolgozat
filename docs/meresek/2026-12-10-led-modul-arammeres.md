# LED-modul: az árammérés és az áramkorlát kimérése (2026-12-10 este, #36)

Az összeállítás: a vezérlő USB-ről, a LED-modul a CAN-on, 24 V-os táp, a multiméter árammérőként a modul 24 V-os
betápjában. A szalag: 24 V-os RGB a CH1–3-on, CCT a CH5–6-on. A modul beállítása: `rgb:1-3 cct:5-6@2700/6500 trip:18000 dead:8`.
A modul a mérését (össz-áram, sín, VIN, hőmérséklet) bekapcsolva 5 s-onként küldi a vezérlőnek (TPDO2). A vezérlő
firmware-e ezt 12-10-től naplózza, és a `list` is kiírja.

| Lépés | A modul mérése | Multiméter |
|---|---|---|
| minden KI | 0 mA | 5 mA (a modul saját fogyasztása a 24 V-ról) |
| RGB 254 | 900 mA | 0,9 A |
| RGB 127 (~18 % kitöltés) | 180–200 mA | 0,191 A |
| `limit:1000`, RGB + CCT 254, a CH_MAX-ok az öntesztből | 660 mA | – |
| `limit:1000`, RGB + CCT 254, `max:100` (az előrecsatolás kikapcsolva) | 980 mA, stabil | 1 A |
| **javított firmware**, `limit:1000`, RGB + CCT 254, a CH_MAX-ok az öntesztből | **980 mA, stabil** | **1 A** |

## Következtetés

- **A modul árammérése pontos és átlagot mér:** a PWM-mel nem szinkronban, 10 ms alatt kb. 460 mintából átlagol. Kis
  kitöltésnél is egyezik a multiméterrel. Az a feltevés, hogy „csúcsot mér” (j105), nem igaz.
- **Az áramkorlát visszacsatoló része jó:** 1 A-es korlátnál 980 mA-en áll be.
- **A hibát az előrecsatolás okozza** (`compute_k`, `modul-fw/core/led_engine.c`). A csatornák maximumát (CH_MAX) az
  önteszt egyetlen ADC-minta csúcsából veszi, 30 ms alatt. Ha közben más csatorna is ég, annak árama is beleszámít.
  Ezért túlbecsül, és a korlátnál jobban halványít: itt 660 mA-re, a j105-ös esetben kialvásig.
  **Javítva (12-10 este):** az előrecsatolás a becslést a mért ÷ becsült aránnyal skálázza (aluláteresztővel,
  `ff_scale`, `led_engine.c`), így a túlbecsült CH_MAX-okkal is a korlátra áll be: 980 mA / 1 A (Linux-teszt: 0,5-,
  1-, 1,5- és 5-szörös CH_MAX-hibával is 940–1030 mA).

## Kis fényerő a szalagon (12-11 éjjel, javított firmware, `dead:8`)

RGB-lámpa fehér (telítettség 0), a CCT KI. Szemre és a modul mérésével:

| Matter-szint | Kitöltés (CIE L*, a 12-08-i gate-mérésből) | A szalag | A modul mérése | Multiméter |
|---|---|---|---|---|
| 1 | 1–2 PWM-lépés (≈ 10–25 ns) | halványan, egyenletesen világít | – | – |
| 10 | ≈ 0,4 % | egyenletes | 20 mA | – |
| 30 | ≈ 1,4 % | egyenletes | 20 mA | – |
| 80 | ≈ 6,9 % | egyenletes | 80 mA | 85 mA (ebből ~5 mA a modul saját fogyasztása) |

- A legkisebb szint (1) is ad fényt, villódzás nélkül: a prémium halványítás (D92) a `dead:8` holtidővel működik.
- 80-as szinten a modul mérése egyezik a multiméterrel. 10 és 30 között 20 mA-t mutat: ez a mérés felbontásának alja
  (egy ADC-lépés ≈ 16 mA), kis fényerőn az árammérés csak durva. A korlátot ez nem érinti (nagy áramnál működik).

## A LED-modul ki- és bedugása a buszon (D22, 12-11 éjjel)

A vezérlő 24 V-ról és USB-ről; az RGB-lámpa fehér, 80-as szinten. A LED-modul buszkábelét kihúztuk, ~5 s után visszadugtuk.

- A szalag visszajött a tárolt állapottal (RGB BE, 80-as szint; a modul ismét 100 mA-t mér) – **a D22 működik**.
- **De a vezérlő közben újraindult:** `E BOD: Brownout detector was triggered`, majd `rst:0x3`. A 3,3 V-ot az LMR36015 24 V
  jelenlétében a 24 V-ról állítja elő, tehát nem a busz 5 V-jának beesése az ok. Lehetséges: a csatlakozó tüskéinek
  érintkezési sorrendje (CAN / GND tranziens), földpont-ugrás az áramlökés pillanatában, ESD. **Nyitott** – mérése:
  szkóppal a vezérlő 3V3-ja és a V_BUS, single trigger a 3V3 lefutó élére, majd bedugás.

## Más észrevételek

- A `cfg` újraküldése után a modul kimenetei KI maradtak (a vezérlő nem állította vissza a lámpák állapotát).
  **Javítva:** változatlan lámpacsoportokkal az állapot megmarad; a hiányzó limit/trip az alapértékre áll; a CH_MAX-ot
  csak megadva írja (az önteszt eredménye nem vész el).
- A modul hőmérője −5 °C-ot mért: az MCP9701A nem volt beültetve. 12-11-én Balázs beültette: **29,0 °C** (közben a bemeneti
  modul HDC3020-a 27,2 °C-ot mért ugyanott) – a hőmérséklet-mérés működik, a képlet jó.
- A 24 V-os táp és a kábelek ellenállása kb. 0,8 Ω (0,9 A-nél 24,4 → 23,7 V).
