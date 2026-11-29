# Modul-protokoll – specifikáció (F1, protokollverzió 1)

> A vezérlő (ESP32-C6) és a modulok (STM32L433) közötti CAN-protokoll. Döntések: D20, D21, D22, D31, **D127–D133**.
> Kód: `firmware/modul-protokoll/` (hardverfüggetlen C99, Linuxon tesztelve: `make test`).
> A v1, v2 a hardver, az F1, F2 a firmware változata (D130); ami az F1-ből kimarad: `F2-OTLETEK.md`.

## 1. Fizikai réteg és keretek
- CAN 2.0B, **500 kbit/s** (fordítási konstans, `MP_BITRATE`), lánc a JST-XH buszon, lezárás a két végén.
- Normál üzenet: **11 bites ID**, CANopen-mintára: `ID = funkció (4 bit) << 7 | node-ID (7 bit)`.
  Kisebb ID = nagyobb prioritás. A node-ID 1–127, a 0 a vezérlő (illetve „mind”).
- Címkiosztás: **29 bites ID** (HELLO / ASSIGN) – külön ID-tér, nem ütközik a normál üzenetekkel.
- Többbájtos mezők little-endian sorrendben.

| ID | Név | Irány | Tartalom (bájtok) |
|---|---|---|---|
| `0x000` | NMT | vezérlő → modul(ok) | `[parancs, cél node (0 = mind), arg]` |
| `0x080+n` | EMCY | modul → vezérlő | `[kód u16, hibabitek u32]` – új hiba vagy minden hiba megszűnt |
| `0x180+n` | TPDO1 | modul → vezérlő | állapot / esemény (modultípusonként) |
| `0x200+n` | RPDO1 | vezérlő → modul | parancs (modultípusonként) |
| `0x280+n` | TPDO2 | modul → vezérlő | mérések (modultípusonként) |
| `0x300+n` | RPDO2 | vezérlő → modul | beállítás (modultípusonként) |
| `0x580+n` | SDO-válasz | modul → vezérlő | `[op, cím u16, méret vagy hibakód, érték u32]` |
| `0x600+n` | SDO-kérés | vezérlő → modul | `[op, cím u16, 0, érték u32]` |
| `0x700` | HB (vezérlő) | vezérlő → mind | `[állapot, 0 u32]` |
| `0x700+n` | HB (modul) | modul → vezérlő | `[állapot, hibabitek u32]` |
| 29 bit: `uid32 & 0x0FFFFFFF` | HELLO | modul → vezérlő | `[típus \| proto << 4 \| bootloader << 7, hw_rev, fw_major, fw_minor, uid32]` |
| 29 bit: `0x10000000 \| (uid32 & 0x0FFFFFFF)` | ASSIGN | vezérlő → modul | `[node-ID, uid32]` |

`uid32` = CRC-32 (IEEE) a 96 bites STM32 UID 12 bájtjára; a teljes UID a regisztertáblából olvasható.

## 2. Működés
**Címkiosztás (D127, LSS-mintára, egyszerűsítve):**
1. Induláskor a modulnak nincs címe → HELLO 0,0–0,25 s véletlen késleltetéssel, utána 1 s (+ 0–0,25 s) -onként,
   amíg címet nem kap. A véletlenszám a UID-ből van vetve, így az egyszerre induló modulok szétszóródnak; az
   ID-ben lévő UID-hash miatt két HELLO amúgy sem ütközik (különböző ID → arbitráció).
2. A vezérlő a `uid32`-höz az NVS-ből veszi a node-ID-t; ha nincs, a legkisebb szabadat adja és eltárolja
   (**a modul nem tárol semmit**, cseréje egyszerű). → ASSIGN.
3. A modul a saját `uid32`-jét ellenőrzi, átveszi a címet, és azonnal heartbeatet küld.
4. A vezérlőn az első heartbeat után: `ONLINE`, majd `BOOTED` → a vezérlő visszaküldi a modulnak a hiteles
   állapotot (D22). Először látott modulnál előbb `NEW` (→ új Matter bridged endpoint, D21).

**Heartbeat és kiesés:** mindkét irányban 1 s (a modulé a `HB_PERIOD` regiszterrel 0,1–10 s). A vezérlő 3 s
heartbeat nélkül `OFFLINE`-nak veszi a modult (Matter: Reachable = false). A modul 3 s vezérlő-heartbeat nélkül
megtartja a címét és a kimeneteit (D22), csak jelez az alkalmazásnak.

**A vezérlő újraindulása:** induláskor NMT `RESET_COMM` mindenkinek → minden modul újra HELLO-zik, és (az NVS
miatt) ugyanazt a címet kapja vissza. Ha ez a keret elveszne: ismeretlen node-ID-jű heartbeatre a vezérlő
címzett `RESET_COMM`-ot küld.

**Regiszterelérés (SDO-szerű, egy keretpár):** `op` = `0x01` olvasás / `0x02` írás; válasz `0x41` / `0x42`
(a `méret` bájt a regiszter mérete), hiba esetén `0x7F` és hibakód. Modulonként egyszerre egy kérés; 100 ms
után a vezérlő időtúllépést jelez.

| Hibakód | Jelentés |
|---|---|
| 1 | nincs ilyen regiszter |
| 2 | csak olvasható |
| 3 | csak írható |
| 4 | érvénytelen érték (nem fér bele, tartományon kívül) |
| 5 | a művelet nem sikerült |
| 6 | hibás kérés |

**NMT-parancsok:** `0x81` újraindítás, `0x82` RESET_COMM (cím elfelejtése, új HELLO), `0x90` belépés a
bootloaderbe (#37), `0x91` azonosítás (villogás `arg` másodpercig; Matter Identify).

**Heartbeat-állapot:** `0x05` működik, `0x40` bootloader, `0x41` hiba (a kimenetek hiba miatt KI).

## 3. Regisztertábla – közös rész (minden modulon)
L = a könyvtár kezeli; a többit a modul firmware-e adja. W1C = írással a megadott bitek törlődnek.

| Cím | Név | Típus | Hozzáférés | Megjegyzés |
|---|---|---|---|---|
| `0x0000` | PROTO_VERSION | u8 | R, L | 1 |
| `0x0001` | HW_TYPE | u8 | R, L | HW-ID sáv: 1 LED, 2 relé (24 V), 3 bemeneti, 4 relé (12 V), 15 firmware-ből (D89) |
| `0x0002` | HW_REV | u8 | R, L | |
| `0x0003` | FW_VERSION | u16 | R, L | major << 8 \| minor |
| `0x0004–6` | UID0–UID2 | u32 | R, L | a 96 bites UID |
| `0x0007` | UID32 | u32 | R, L | CRC-32 (a címkiosztás kulcsa) |
| `0x0008` | NODE_ID | u8 | R, L | |
| `0x0010` | ERROR_FLAGS | u32 | R/W1C, L | hibabitek (lent) |
| `0x0011` | HB_PERIOD | u16 | RW, L | ms, 100–10000 |
| `0x0012` | UPTIME | u32 | R | s |
| `0x0020` | VBUS_MV | u16 | R | a modulhoz jutó V_BUS (PC1) |
| `0x0021` | VIN_MV | u16 | R | 12–26 V-os terhelési táp (PB1; LED, relé) |
| `0x0022` | TEMP | i16 | R | NYÁK, 0,1 °C (MCP9701A) |
| `0x0023` | MCU_TEMP | i16 | R | 0,1 °C |
| `0x0030` | CAN_ERRORS | u16 | R | TEC << 8 \| REC |
| `0x0031` | CAN_BUSOFF | u16 | R | bus-off események száma |

**Hibabitek** (ERROR_FLAGS, heartbeat, EMCY): 0 V_BUS alacsony · 1 VIN hiányzik/alacsony · 2 túlmelegedés ·
3 túláram (hardveres lekapcsolás volt) · 4 kiégett biztosíték · 5 CAN-hiba (error passive / bus-off) ·
6 érvénytelen HW-ID · 7 önteszt-hiba (D125) · 16–31 modultípusonként.

**EMCY-kódok** (CiA 301-hez igazodva): `0x0000` minden hiba megszűnt · `0x2300` túláram · `0x3100` feszültség ·
`0x4200` hőmérséklet · `0x5000` hardver (biztosíték) · `0x8100` kommunikáció.

## 4. A határ a vezérlő és a modul között (D131, D132)
**A modul a saját hardverét ismeri, a vezérlő a jelentést.** A modul fizikai mennyiségekben beszél (csatornaérték,
mA, mV, bemenet-él, ms), Matter-fogalmat nem ismer; nála van minden, ami időkritikus vagy a biztonsághoz kell
(PWM, dithering, átmenet, túláram, pergésmentesítés, relé-reteszelés és max. BE-idő betartatása). A vezérlőnél a
jelentés: Matter, színkeverés, kattintásfelismerés, a beállítás (D128 – NVS, minden BOOTED után leküldve),
a helyi szabályok, ha a HA nem elérhető (D132), a modulok firmware-képei.

## 5. LED-modul (HW_TYPE 1, D133)
**RPDO1 – csatornaértékek** (vezérlő → modul): `[b0: első csatorna (0–5) | (darab − 1) << 3, b1: átmenet,
b2–7: 1–3 × u16 érzeti érték]`, hossz = 2 + 2 × darab. Érték: 0 = KI, 65535 = teljes fényerő, érzeti skálán
(a modul számolja át fényre és PWM-re – D92). Átmenet: 0,1 s-ban (0–254), 255 = a `LED_TRANSITION_MS`
regiszterből (hosszú átmenet, pl. ébresztőfény). Egy RGB-csoport egy keret, a hat csatorna két keret.
Túláram-lekapcsolás után minden KI marad, amíg új RPDO1 nem jön (D129).

**TPDO1 – állapot** (változáskor): `[6 × csatorna-állapot, modulflagek]`.
Csatorna: bit0 világít · bit1 nincs szalag · bit2 kiégett blokkbiztosíték · bit3 átütött FET · bit4 önteszt lefutott
(D125) · bit5 áramkorlát miatt halványítva. Modul: bit0 túláram-lekapcsolás volt · bit1 a beállítás megjött.

**TPDO2 – mérések** (5 s-onként, ha világít valami, különben 60 s-onként): `[össz-áram mA, sín mV (biztosíték
után), bemenet mV (biztosíték előtt), hőmérséklet 0,1 °C (i16)]`.

| Cím | Név | Típus | Hozzáférés | Megjegyzés |
|---|---|---|---|---|
| `0x1000` | LED_CHANNELS | u8 | R | 6 |
| `0x1001` | LED_PWM_HZ | u16 | R | 25000 |
| `0x1002` | LED_CONFIGURED | u8 | RW | a vezérlő a beállítás végén 1-et ír; addig minden KI (D128) |
| `0x1010` | LED_CURRENT_LIMIT | u16 | RW | össz-áram korlátja, mA (firmware, ≤ 15000 – D99) |
| `0x1011` | LED_TRIP | u16 | RW | hardveres lekapcsolás küszöbe, mA (COMP2 + DAC – D53) |
| `0x1012` | LED_TRANSITION_MS | u32 | RW | hosszú átmenet ms-ban |
| `0x1020+ch` | LED_CH_MAX | u16 | RW | a csatorna árama teljes kitöltésnél, mA (0 = ismeretlen; az önteszt kitölti) |
| `0x1030+b` | LED_BLOCK_FUSE | u16 | RW | blokkbiztosíték névleges árama, mA (D76, D99) |
| `0x1040+ch` | LED_CH_LEVEL | u16 | R | aktuális érték (átmenet közben is) |
| `0x1050+ch` | LED_CH_STATUS | u8 | R | mint a TPDO1-ben |
| `0x1060+ch` | LED_CH_DEADTIME | u16 | RW | holtidő-kalibráció PWM-lépésben (ennél rövidebb impulzus nem ad fényt – D92) |

Saját hibabit: 16 = átütött FET (a csatorna KI-parancsra is világít).

**A beállítás (D128) a vezérlőn szövegként** (NVS, konzol, fix bemutató-beállítás – `firmware/vezerlo-core/vz_config.h`):
`cct:1-2@3000/6000 rgb:3-5 mono:6 limit:9000 trip:16000 max:3000 fuse:3=4000 dead:120` – a csatornák 1–6, a
blokkok 1–3 (a NYÁK feliratai szerint). A CCT szalag egy blokkra kerül (1-2, 3-4, 5-6; az első a meleg), az RGB
bármely 3 egymást követő csatornára. BOOTED után a vezérlő ebből írja a regisztereket, a végén `LED_CONFIGURED = 1`,
utána a lámpák utolsó állapotát.

**Keverés a vezérlőn (D131):** Matter CurrentLevel 1–254 → érzeti p = level / 254; CCT: a két szalag aránya a
mired-skálán lineáris, a végeken 1 mired tűréssel (a Matter egész miredet küld); max. fényerős (D16) vagy állandó
összfényű; RGB: HS → sRGB → lineáris, XY → lineáris sRGB (D65), CT → xy (Kim-féle közelítés); mind lineáris fényben,
a kimenet csatornánként `mp_led_light_to_u16`.

## 6. Relémodul (HW_TYPE 2 / 4) – JAVASLAT, Balázs jóváhagyására vár
A D131 szerint a modul tartatja be a reteszelést és a leghosszabb BE-időt (a vezérlő kiesésekor is).

**RPDO1 – kimenetek:** `[maszk, értékek, (BE-idő u16, 0,1 s)]` (2 vagy 4 bájt). A BE-idővel impulzus (pl. kapunyitó):
lejártakor a relé magától KI. **TPDO1 – állapot** (változáskor): `[kimenetek, flagek, kért állapot]`; flagek: bit0
beállítva · bit1 időkorlát kapcsolta KI · bit2 reteszelés miatt elutasítva · bit3 irányváltás, holtidő telik ·
bit4 kevés a tekercsfeszültség (24 V-os tekercs: < 18 V, 12 V-os: < 9 V → `MP_ERR_VIN_LOW` + EMCY).

Reteszelt pár (K1–K2, K3–K4; pl. redőny fel/le): a kettő soha nincs egyszerre BE; irányváltáskor az egyik azonnal KI,
a másik a holtidő (alap 500 ms) után BE; ha egy parancs mindkettőt kéri, a pár marad.

| Cím | Név | Típus | Hozzáférés | Megjegyzés |
|---|---|---|---|---|
| `0x2000` | RELAY_COUNT | u8 | R | 4 |
| `0x2001` | RELAY_STATE | u8 | R | kimenetek (bit0 = K1) |
| `0x2002` | RELAY_INTERLOCK | u8 | RW | bit0: K1–K2, bit1: K3–K4 |
| `0x2003` | RELAY_DEADTIME | u16 | RW | ms, 50–10000 (alap 500) |
| `0x2004` | RELAY_CONFIGURED | u8 | RW | a beállítás végén 1; addig minden KI (D128) |
| `0x2010+k` | RELAY_MAX_ON | u32 | RW | ms, ennyi után magától KI (0 = nincs; ≤ 1 nap) |
| `0x2020+k` | RELAY_SWITCHES | u32 | R | kapcsolások száma az indulás óta |

Beállítás a vezérlőn: `pair:1-2 max:1=35000 max:2=35000 dead:500` (K1–K4).

## 7. Bemeneti modul (HW_TYPE 3) – JAVASLAT, Balázs jóváhagyására vár
A modul pergésmentesít (bemenetenként 1–5000 ms, alap 30 ms) és éleket küld időbélyeggel; a jelentés a vezérlőn
(D131).

**TPDO1 – él:** `[bemenet, új állapot, idő u16 (a modul ms-számlálója), összes állapot, sorszám]` – az idő az első
stabil pillanaté (nem a pergésmentesítés végéé), így a nyomás hossza pontos; a sorszámból a vezérlő látja, ha
keret veszett el. **TPDO2:** `[0, hőmérséklet i16 (0,01 °C), páratartalom u16 (0,01 %)]` (HDC3020, alap 60 s) vagy
`[1, bemenet, mV u16]` (analóg bemenet, ha a változás ≥ a beállított küszöb). Beállítás előtt nem küld élt.

| Cím | Név | Típus | Hozzáférés | Megjegyzés |
|---|---|---|---|---|
| `0x3000` | IN_COUNT | u8 | R | 7 (IN0–IN6) |
| `0x3001` | IN_STATE | u8 | R | pergésmentesített állapotok, invertálás után |
| `0x3002` | IN_CONFIGURED | u8 | RW | a beállítás végén 1 |
| `0x3003` | IN_INVERT | u8 | RW | fordított logikájú bemenetek (pl. Hall: LOW = zárva) |
| `0x3004` | ENV_PERIOD | u16 | RW | s (0 = soha) |
| `0x3005` / `0x3006` | ENV_TEMP / ENV_RH | i16 / u16 | R | 0,01 °C / 0,01 % |
| `0x3010+i` | IN_MODE | u8 | RW | 0 KI, 1 digitális, 2 analóg |
| `0x3020+i` | IN_DEBOUNCE | u16 | RW | ms |
| `0x3030+i` | IN_ANALOG | u16 | R | mV a lábon |
| `0x3040+i` | IN_ANALOG_DELTA | u16 | RW | mV, ennyi változásnál TPDO2 (0 = nem küld) |
| `0x3050+i` | IN_EDGES | u32 | R | élek száma |

**A vezérlőn (vz_input):** nyomógomb → a Matter Generic Switch eseményei: lenyomás, 500 ms után hosszú nyomás,
rövid/hosszú felengedés, 350 ms szünet után „többszörös nyomás vége” (1 = rövid, 2 = dupla); kapcsoló, ajtó,
mozgás → BE/KI. Beállítás: `btn:0 door:1 pir:2 switch:3 analog:4@100 inv:1 deb:1=50 env:60` (IN0–IN6; a fel nem
soroltak KI).

**Helyi szabályok (D132)**, ha a HA nem elérhető: `3.0:short=toggle:5.1` = a 3-as modul IN0-jának rövid nyomása → az
5-ös modul 1. lámpája (LED-modulon) vagy K1-je (relémodulon) ki/be. Feltétel: short, double, long, on, off;
művelet: toggle, on, off.

## 8. Kapcsolat a CANopennel (a dolgozathoz)
Nem CANopen-stack, de annak fogalmait követi (D31): funkciókód + node-ID az azonosítóban és a prioritás (CiA 301),
heartbeat (a CANopen node guarding utódja), SDO → expedited, 4 bájtos regiszterelérés (16 bites cím a 16 + 8 bites
index/subindex helyett), PDO → előre egyeztetett, rövid adatkeretek, EMCY → hibaesemény, NMT → állapotvezérlés,
LSS (CiA 305) → az F1-ben egyszerűsített HELLO/ASSIGN; később LSS Fastscan lehet (D127).
