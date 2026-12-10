# Moduláris okosotthon platform (korábban ModuNode) – projekt áttekintés (Claude-nak)

> Ezt a fájlt a gyökér `CLAUDE.md` minden munkamenet elején betölti. Legyen **tömör és naprakész** (kb. 150 sor
> alatt): ha valami változik, itt is frissüljön; a részletek a specifikációkban, a `DONTESEK.md`-ben és a
> `beszelgetesek/`-ben. Utolsó frissítés: 2026-12-09.

## Cél
Szakdolgozat: **Moduláris okosotthon platform** (korábbi munkanév: ModuNode, D26). Egy **node** = ESP32-C6
vezérlő + JST-XH láncon csatlakozó **modulok** (LED, relé, általános bemeneti), mindegyik modulon saját STM32
(STM32L433RCT3, D78). A node **Matter-híd** (Thread / Wi-Fi / Ethernet) a **Home Assistant** felé, a modulok bridged
endpointok. ESPHome csak gyors demókhoz. Audió nincs a rendszerben (D29). **12–26 V-os tápra tervezünk (12 vagy 24 V, D71)**; a későbbi ötletek:
`V2-OTLETEK.md`.

## Aktuális állapot (2026-11-02)
- ✅ `firmware/esphome-demo` → `cp-01-esphome-demo` · ✅ `firmware/matter-c6` (Thread, HA-ba párosítva, szín csak
  részben) → `cp-02-matter-thread-ha` · ✅ breadboard 24 V-os LED-meghajtó, 2 csatorna (D15)
- 📝 CCT szalag firmware (D16): prompt kész, **még nincs lefuttatva**
- 🔧 **Firmware v1 (#24, 11-26 – 12-08):** modul-protokoll + modulmag + vezérlő-mag (D126–D133, Linux-tesztek); Matter-híd (`vezerlo-c6`,
  D135), 8 MB-os flash (D137). **12-08: a vezérlő teljesen beültetve (W5500 is él), a LED-, relé- és bemeneti modul felprogramozva
  (`modul-stm32`, Nucleo ST-Link), mindhárom a CAN-on a vezérlővel** (Matter → CAN → PWM / relé igazolva; mérések:
  `docs/meresek/2026-12-08-led-modul-gate/`). **12-09: Threaden a HA-ban, a LED- és a relémodullal.**
  Nyitott (#36 lépései): relé-visszajelzés a Matterbe, bemeneti események, holtidő szalaggal. CAN-lezárás mindkét végen kötelező (lezárás nélkül terheléssel hibás)
- 🔌 Specifikációk: `MODULMAG-SPEC.md`, `VEZERLO-SPEC.md`; **mind az öt KiCad-lap kész** (D71–D80: STM32L433RCT3, izolált CAN – D94,
  N-FET a GND-ágban, 1 oz + fedetlen nagyáramú sávok – D82); ellenőrzés: `hardware/gen/ellenorzes.py`; darabjegyzék: `hardware/bom/`;
  konzulensnek: `docs/komponenslista.md` + `hardware/out/kapcsolasi-rajzok-2026-10-27.pdf`.
- 💰 **D84–D85 (10-22/23): legolcsóbb beszerzés** – minden az LCSC-ről a JLC-s NYÁK-rendeléssel (~17,5 eFt, 11-02); a megszűnt NTD5C648NL /
  NTMFS5C604NL helyett NCE6080K / NCEP6090AGU; F201 NANO² **20 A** (D99: tartósan 75 % → 15 A össz-áram); betáp-sorkapcsok DG128.
- ✏️ **D67:** a kézzel szerkesztett lapnál a `.kicad_sch` a forrás – **10-23 óta mind az öt lap kézi** (`hardware/gen/kezi-lapok.txt`;
  a `build.sh` ezeket csak ellenőrzi); munkafolyamat: `hardware/README.md`
- 🛠️ **D86–D91 (10-23 – 10-27):** JLC-szabályok, elrendezés; **a LED-modul kézzel huzalozva és átnézve** (maszknyitás – D82,
  fő áramutak: `gen/aramut.py` – D91); a konzulens visszajelzése beépítve (D90); a Gainta-ház rajzából ellenőrizve (`NYAK-ELOKESZITES.md`).
  **Konzultáció 10-28** – válaszok és nyitott kérdések: `docs/konzultacio/2026-10-27-valaszok.md`; D92: prémium halványítás.
- 📦 `SAMPLE-KERESEK.md` – TI kérés + rendelés leadva (10-19)
- 📋 `NYAK-ELOKESZITES.md` – ami a rajz/layout előtt még nyitott
- ⏰ **NYÁK-rendelés: 2026-11-05** (D97; vezérlő + LED- + relé- + bemeneti modul) – ütemterv: `UTEMTERV.md`
- ✍️ **Dolgozat (#23, D115–D118):** a szöveget Balázs írja (D118); a bevezetés elkezdve; követelmények: `docs/kovetelmenyek-gyujtes.md`, a fa: `docs/kovetelmeny-fa.md` + ábra `dolgozat/figures/kovetelmenyfa.drawio` (mind a 7 ág kész, betűk A–G – D119–D123); **a 3.1 Követelmények szövege kész** (`03-rendszerterv.tex`, a B–G ág Claude-tól Balázs utasításai alapján), az ábrák: `make abrak` (draw.io flatpak), forrásuk `figures/kovetelmenyfa.py`; következik a 3.2 Architektúra és a 3.3–3.5; szöveg: funkciónév, nem típusszám
- 📄 A régi Design Reference és BOM a Windows-os `Documents\szakdolgozat` mappában van (nincs a repóban); a beadható
  2 oldalas docx-specifikáció **elavult** (még I²C/I²S busz, MCU nélküli modulok, audió).

## Architektúra (részletek: a két spec)
- **Busz (D28, D38, D52, D71):** JST-XH 4 tű – **1 V_BUS (5 V), 2 GND, 3 CAN_L, 4 CAN_H**, laponként 2 átmenő XH;
  nincs 24 V a láncon. **A LED-modul leválasztva (D94)**: a modulokon CA-IS3052G izolált transceiver (±58 V; a relén és a bemenetin a két
  oldal 0 Ω-mal összekötve), a LED-modul logikája izolált DC-DC-ről (B0505S-1WR3); a vezérlőn TCAN1044AV (±58 V). Lezárás: sima 120 Ω
  jumperrel, csak a lánc két végén. CAN-bitráta firmware-ből állítható (D34). Bekötési szabály: **a vezérlő és
  minden modul egy (12–26 V-os) tápról, csillagpontosan** (több lebegő SELV-táp is mehet, 0 V egy ponton – D77);
  busz-kábel AWG22. A csillagpont-szabály a nem leválasztott lapokra (vezérlő, relé) kell; CAN-fojtó-hely minden lapon.
- **V_BUS = központi 5 V (D71):** a vezérlő adja **minden modul logikai tápját** – LMR33630 (5,2 V, 3 A) → LM66200
  (VAGY az USB-vel) → TPS2595 eFuse (**2 A**, 5,7 V-os vágás). **USB-ről is van V_BUS** (1–2 modul teszteléséhez).
  A modulon csak 5 V-os TVS (ESD); minden modul méri a hozzá jutó V_BUS-t (PC1).
- **Modul-MCU (D27 → D78):** **STM32L433RCT3** (75 db; LQFP64, lábra azonos az F303RET6-tal – 8 db tartalék a relé-/bemeneti
  laphoz); 1 ADC, nincs TIM8, 256 KB flash; CAN PA11/PA12; saját CAN-bootloader kell;
  MCU-független protokoll + vékony hardverréteg (`can_hw`, `pwm_hw`, `flash_hw`). Kvarc 8 MHz.
- **Modulmag tápja (D71, D80):** a busz +5V-ja → AP2112K-3.3 (kis ejtésű LDO, kerámiával stabil); 24 V a modulmagon nincs. A LED- és a
  relémodul a terheléshez saját 12–26 V-ot kap (VIN_SENSE a PB1-en), a bemeneti modulon nincs 24 V.
  A vezérlő LMR33630-a max. 36 V → **a tápot ≤ 26 V-ra állítani** (D57 marad).
- **HW-ID és HW_REV (D71, D89):** 16 sáv (R_top 10 k + R_bottom): 0 = hiba, 1 LED, 2 relé (24 V-os tekercs), 3 bemeneti,
  4 relé (12 V-os tekercs), 5–14 későbbi, **15 = a firmware-ből megadott** (csak R_top). Mindkét osztó a modul saját lapján (D89).
- **Lábkiosztás (D54, D79; CubeMX-ben ellenőrizni):** modulmag: CAN PA11/12, USART3 PC4/5, SWD, HSE, HW-ID PC0,
  VBUS_SENSE PC1, LED PC13; VIN_SENSE (24 V) **PB1** a LED- és a relémodulon. LED-modul: TIM1 PA8–10 + TIM15 PB14/15 + TIM16 PB8,
  I_SENSE PA3 (COMP2 → TIM1/15/16 break), DAC1 PA4, DRV_EN PB12. Relé: PB12–15.
  Bemeneti: 7 bemenet (PA0–PA6, ADC-képes) külön EXTI-vonalon, I²C1 PB8/9 (D100).
- **Modulok (v1):**
  - **LED (D43, D47, D53):** 6 csatorna (2 × RGB / 3 × CCT / 6 × egyszínű), low-side → a közös vezeték a +24 V;
    3 × [+24 V, CHa, CHb]; 10 A/csatorna, össz. 15 A (D84, D99: F201 20 A, FET-hűtés In2 + B.Cu, réz drót a nagyáramú utakon, C203 low-ESR); UCC27524 + 60 V-os FET, 25 kHz. Mérés: 24 V a biztosíték
    előtt/után, össz-áram (1 mΩ + INA181A2) → COMP2 + DAC-küszöb → TIM1/TIM15/TIM16 break (hardveres lekapcsolás).
    D65: FET NCE6080K (DPAK; D85 – az NTD5C648NL megszűnt), blokkbiztosíték a szalaghoz (D76), csatornánként gate- és drain-LED, drain → ADC.
    D78: polaritásvédelem **N-FET a GND-ágban** (NCEP6090AGU – D85, az LM74700 helyett), hőmérő **MCP9701A**; csavaros sorkapocs (D79).
  - **Relé (D62):** 4 × Schrack RTD14024 (16 A, 24 V DC) + ULN2803A; kimenet COM + NO (4 × 2 pólus);
    230 V-ra tervezve (≥ 8 mm + marás); fogyasztásmérés v2 (D37).
  - **Általános bemeneti (D44, D51, D66, D100):** 7 bemenet külön 3 tűs JST-PH-n; 10 k felhúzás a csatlakozó oldalán + 10 k soros + 10 nF (D75)
    (+ osztó-footprint 5/12/24 V-hoz) + ESD; 2 érzékelő-tápcsoport (IN0–IN3, IN4–IN6; 3,3 / 5 V jumperrel, PTC-vel, külön 3,3 V-os
    LDO); HDC3020 a NYÁK-on + 4 tűs PH I²C-csatlakozó külső érzékelőhöz.
  - **Vezérlő (D45, D58–D61):** ESP32-C6-WROOM-1-N8 (D84; fém szekrénybe -1U, ugyanarra a footprintre – D63), W5500 +
    MagJack (opcionálisan beültetve), TCAN1044AV (±58 V), USB-C (táp busz nélkül), 2 XH, RGB LED + táp-LED;
    3,3 V: LMR36015; 5 V: LMR33630 + LM66200; V_BUS: TPS2595 (D71). Bemenet 12–26 V (F1 2 A, Q1 N-FET a GND-ágban – D78).
- **Mechanika (D50, javaslat):** DIN 43880-as ház-forma, a NYÁK a ház alján; felső váll: 24 V + busz + jumper,
  alsó váll: terepi csatlakozók, előlap: LED-ek fényvezetővel. 4 M (~66 × 85 mm NYÁK) a vezérlő, LED- és
  relémodul és a bemeneti modul is (D100; korábban 6 M). NYÁK: 4 réteg, SMD csak felül, stencil (D42).
- **Okos modulok (D20, D31):** UID-alapú címkiosztás, egységes regisztertábla, firmware-frissítés a buszon;
  protokoll CANopen-fogalmakkal (heartbeat, SDO/PDO-szerű, LSS-szerű).
- **Matter (D21):** Aggregator + modulonként Bridged Node endpoint (UID → endpoint az NVS-ben); új modul
  újrapárosítás nélkül. **Állapot (D22):** kiesésnél a modul tartja az utolsó állapotot.
- **Tűzvédelem (D30, javaslat):** biztosíték a forrás oldalán, LED-táp ágakra bontva (≤ 100 W/ág), rugós sorkapocs (LED-betáp: csavaros, D79/D84)
  + érvéghüvely, álmennyezetben V-0 vagy fém ház, relémodul elosztódobozban; a firmware-es hőmérés (MCP9701A) csak harmadik réteg.

## Hardver – amit tudni kell
**ESP32-C6:** egymagos 160 MHz RISC-V, **nincs PSRAM**, **nincs Classic BT** (BLE 5.3), Wi-Fi 6 **csak 2,4 GHz**,
802.15.4 (Thread/Zigbee – egyszerre csak az egyik), 2 TWAI, **nincs Ethernet-MAC** (→ W5500 SPI-n), egy ADC (GPIO0–6).
**Ethernet (W5500) + Thread egyszerre működik** (külön hardver); a Wi-Fi + Thread csak időosztással (közös 2,4 GHz-es rádió).
Nincs olyan ESP32, amiben Ethernet-MAC és 802.15.4 is van; a szűk keresztmetszet a RAM (nincs PSRAM).
A demó-konfigok DevKitC-1-es lábakat feltételeznek:

| Láb (DevKit) | Használat | Megjegyzés |
|---|---|---|
| GPIO8 | WS2812 RGB LED | strapping; a D16 szerint állapotjelző |
| GPIO9 | BOOT gomb | strapping |
| GPIO18 / GPIO19 | relé (demó) / ajtó bemenet (demó) | a vezérlő NYÁK-ján CAN_TX / CAN_RX! |
| GPIO20 / GPIO21 | LED-szalag WW / CW (breadboard, D16) | a NYÁK-on VBUS_EN / VBUS_FAULT |
| kerülendő | GPIO4, 5, 8, 9, 15 (strapping) · 12–13 (USB) · 16–17 (UART0) | |

**Tervezési elvek:**
- **Bekapcsoláskor minden kimenet KI** (firmware: `restore_mode: ALWAYS_OFF`; a gate driverek EN-je lehúzva; a CAN
  TXD-k felhúzva → recesszív busz).
- **24 V-os sín:** 60 V-os FET, 12 V-os gate-driver-táp (MC78L12); EMC: fázistolás, dithering, gate-ellenállás,
  CM fojtó / snubber csak footprint (D24).
- **D71 óta nincs a NYÁK-okon:** P78E05, NCP1117 (a készlet megmarad másra); a D94 óta az SN65HVD230 sem (a modulokon CA-IS3052G). **LMR36015** (csak a
  vezérlőn): VQFN-HR, reflow + stencil, a B (1 MHz) változat. **LMR33630ADDA:** HSOIC-8 PowerPAD.
- **XH vs. PH:** XH a busz (2,5 mm), PH az érzékelők (2,0 mm) – nem dughatók egymásba.
- **Ajtóérzékelés:** AH1911 Hall + mágnes (mágnesnél LOW = csukva).

**Készlet:** ~50 Schrack 24 V SPDT relé · 8 STM32F303RET6 (tartalék) · ~200 P78E05-1000 · NCP1117ST33 (tekercs) · 5 AH1911
(a komódhoz ≥ 6 kell) · 74HCT14D (36) · WS2812C-2020 · LM3940, LM2576S, ACS758, LM2902/2904, IRFR1205, BT137,
LH1522 · IRFP064N, FDP2532, IRL3713, IRF5305, SUM110P08 · W5500-modul (breadboard-teszthez) · reflow-kemence ·
**75 STM32L433RCT3** · **86 SN65HVD230D** · 105 MCP2517FD · 200 TC2117-3.3 · ~21 MCP9701A · 150 zöld 0603 LED (522 nm) ·
5 CT10 reed · 35 + 28 × 25 MHz-es oszcillátor · IRFR120N, BSS138, MCP121, TSR 1-2433, MFRC522, ATWINC1500 stb.
Részletek: `beszelgetesek/2026-10-14-alkatreszkeszlet-p78e05.md`, `…/2026-10-21-alkatreszkeszlet-2.md`. Az AliExpress-rendelésből kimaradt az
SCT-013-030 (v2) és az ULN2803A.

## Szoftver / környezet
- Fejlesztői gép: MSI laptop, **Linux Mint (Cinnamon)**; Balázs Linuxban kezdő. EDA: **KiCad**.
- ESPHome 2026.9 venv: `~/.venvs/esphome` · ESP-IDF **v5.5.5**: `~/esp/esp-idf-v5.5.5`
- Matter: `espressif/esp_matter` ~1.5.0 (lockolva: 1.5.1) managed komponens; nincs connectedhomeip klón, chip-tool sem.
- Otthon: **Home Assistant + Thread border router**; párosítás a HA Companion appal (Android: teszt VID 0xFFF1 /
  PID 0x8000 a Google Home Developer Console-ban); HA Matter Server: **„Enable test-net DCL usage” bekapcsolva**.
- Repó: `Cloudhunter77/szakdolgozat`; tervezés a claude.ai „szakdolgozat” Projektben – a `docs/kontextus/` a két
  hely közös anyaga (D13).

## Nyitott kérdések / teendők
- [ ] **A konzultáció (10-28) után még nyitott** (kész: D93, D94; **D96** – az U2 marad, relé: D107 Zener + R117 a COM-ágban, bemeneti: <!-- #2 -->
      csak leírás): F202–F204 megjegyzése érthetőbben; firmware: COMP2-küszöb a csatornaáramokból (átlapolódás), **a TIM1 csatornái fázisban eltolva (D99 – a C203 ripple-árama)**, a frekvencia-dithering
      minden időzítőn egyszerre
- [ ] **Beültetés előtt:** a relékimenet THT sorkapcsainak névleges értéke (≥ 16 A / 250 V, D83) és a magasságok a Gainta-ház <!-- #3 -->
      vállához (relé ~16 mm, sorkapcsok, elkók); 12/24 V-os bemenethez az osztót beültetni (D66, D81 elvetve)
- [ ] **Rajz közben:** a két spec „ellenőrizni” fejezete (CubeMX; kvarcok CL-je; F1/USB-C/gombok típusa; <!-- #5 -->
      ~~W5500 MDI-hálózat~~ ✅ (D72, WIZnet-referencia); MagJack lábkiosztása (KiCad Hanrun-szimbólum szerint); RGB LED + 74HCT14 vagy WS2812B-V5)
- [ ] **DIN-ház (D73):** Gainta D4MG, NYÁK 86,5 × 68 mm, mind a négy lap (D100) ✅; a ház rajzából ellenőrizve (10-27): a ~13 és <!-- #6 -->
      ~73,5 mm-es belső bordák a vezérlő J6/J5-jét és a relé sorkapcsait érintik → **egy D4MG-t venni és lemérni a rendelés előtt**
- [ ] NE556-os panel 24 V-ra: van-e rajta stabilizátor? Ha nincs: 78L12; az IRL3713 helyére FDP2532 <!-- #15 -->
- [ ] **Rendelések lezárása és követése** (D107–D114) <!-- #17 -->
  JLC W2026111100140737 fizetve ($90,63, DHL, 4 NYÁK × 5 db + közös stencil, LED v3 = Y17). LCSC: a WM2611110065-öt lemondták; az új kosár 103 tétel 5 vezérlő + 5 LED + 2 relé + 2 bemeneti modulhoz (D111), LMR36015FBRNXR (D113), Global Direct $266,47 vámmal együtt, $200 alatt kell maradni (D114). TI-jegy: CS3690852 (11-11).
  - [ ] LCSC-kosár kifizetése (Global Direct, ~$266), rendelésszám felírása
  - [ ] Hestore-kosár kifizetése (XH buszkábel 10 db, SPH-200BK26, PHR-3/4 + a közitermi tételek)
  - [ ] AliExpress-kosárból a 3 kábel kivétele (a fiókcsillapító ráér)
  - [ ] A lemondott LCSC-rendelés visszatérítése ($172,95) megjött-e
  - [ ] TI-jegy (CS3690852) válasza: ha adnak mintát, a TI-tételek kivehetők a következő rendelésből
  - [ ] A rendelésszámok a NAPLO-ba
  - [ ] JLC-csomag (DHL) megérkezett
  - [ ] LCSC-csomag megérkezett (7–15 munkanap)
- [ ] **Beszerzés a beültetéshez** (a 11-10-i checklist 4. pontja) <!-- #20 -->
  - [ ] Forrasztópaszta Sn63Pb37, Type 4
  - [ ] Folyasztószer, izopropil-alkohol, kaptonszalag
  - [ ] 24 V-os táp (≥ 5 A) és 24 V-os LED-szalag a teszthez
  - [ ] 1,5 mm²-es drót a relé COM-jához (D103), tömör rézdrót a LED-modul nyitott sávjaira
  - [ ] A relékimenetek sorkapcsai (16 A / 250 V, D83) megvannak-e
  - [ ] Kézben van-e: 5 IRFR1205 (vezérlő Q1), 2 IRFR120N (relé Q100), 8 db 5,08 mm-es MKDS (relé J101–J104)
- [ ] **Beültetés és élesztés** (amikor a NYÁK-ok és az alkatrészek megjöttek) <!-- #21 -->
  - [ ] Megnézni, hogyan tette a JLC a négy lapot a stencilre (a 10 mm-es sávoknál szétvágható)
  - [ ] Stencil-rögzítőkeret a relé- és a bemeneti modul tartalék lapjaiból
  - [ ] Pasztanyomás → beültetés → reflow
  - [ ] Áthidalók forrasztása: modulmag JP2/JP3, vezérlő JP4/JP5 (ha nincs fojtó), bemeneti JP301/JP302 (1–2 = 3,3 V, 2–3 = 5 V)
  - [ ] XH buszkábelek ellenőrzése multiméterrel bedugás előtt (1 → 1)
  - [ ] Élesztés lapról lapra a mérőpontokon: táp → 3,3 V → MCU → CAN
  - [ ] LED-modul: réz drót a nagyáramú sávokra (D99)
- [ ] **3D-nyomtatott doboz** (OpenSCAD) – a vezérlő, a LED- és a relémodul rögzítése még döntésre vár (D105; a bemenetin 4 × M3 furat) <!-- #22 -->
- [ ] **Szakdolgozat megírása** (LaTeX, dolgozat/ – D115; beadás 2026-12-11 12:00, nyomtatott + Diplomaterv Portál) (due 2026-12-11) <!-- #23 -->
  - [x] Fejezetlista a konzulensnek (#26): docs/konzultacio/2026-11-15-fejezetlista.md
  - [ ] Design Reference + BOM bekerüljön-e a repóba <!-- #16 -->
  - [ ] Beadható specifikáció (docx) frissítése; névcsere (D26) a repóban (CLAUDE.md, README) és a dokumentumokban <!-- #14 -->
  - [x] LaTeX-környezet: a kari sablon a dolgozat/-ba, TeX Live telepítése, első PDF build <!-- #25 -->
  - [ ] Vázlat: fejezetlista + a konzulenssel egyeztetni <!-- #26 -->
  - [ ] Fejezet: hardvertervezés (vezérlő, modulmag, LED-, relé-, bemeneti modul; táp, izolált CAN, NYÁK) – most, amíg friss <!-- #27 -->
  - [ ] Fejezet: háttér és technológiák (Matter, Thread, CAN, ESP32-C6, STM32, kapcsolódó rendszerek) <!-- #28 -->
    - [ ] 1. fejezet (Bevezetés) is ebben a munkamenetben – keret 1,5 oldal (D139)
    - [ ] 2. fejezet (Háttér) – keret 6 oldal (D139); következő: Thread-alfejezet
  - [ ] Fejezet: rendszerterv és követelmények (architektúra, busz, döntések indoklása) <!-- #29 -->
    - [x] Commit: a 3.2–3.4 + ábrák (csak a saját fájlok, MI-HASZNALAT-ból csak a saját sor)
    - [ ] Pontosítások a D128/D130/D132 szerint (HA-kiesés: helyi szabályok; vezérlő-kiesés: a modulok tartják az állapotot; beállítás a vezérlőn; mit jelent a v1)
    - [ ] Pali-kivonat újragenerálása a teljes 3. fejezettel
  - [ ] Fejezet: firmware és kommunikációs protokoll <!-- #30 -->
    - [ ] 5. fejezet (Firmware és kommunikáció) – keret 9 oldal (D139)
    - [ ] 6. fejezet (Megvalósítás és mérések, #31) is ebben a munkamenetben – keret 6 oldal (D139)
  - [ ] Fejezet: beültetés, élesztés, mérések, tesztek <!-- #31 -->
  - [ ] Összefoglaló + kulcsszavak magyarul és angolul, irodalomjegyzék, ábrajegyzék <!-- #32 -->
  - [ ] Átolvasás, konzulensi visszajelzés, nyomtatás (12-10), Portál-feltöltés + Beadás (12-11 12:00) <!-- #33 -->
- [ ] **Firmware v1** – modul-protokoll, STM32L433 modulmag, LED-modul, vezérlő (C6: CAN ↔ Matter-híd); a dolgozat beadásáig (12-11) ami bemutatható (due 2026-12-11) <!-- #24 -->
  - [x] **matter-c6 firmware:** a 10-11 óta nem commitolt módosítások (app_driver.cpp, app_main.cpp, app_priv.h, új status_led.cpp/.h) – commit vagy eldobás <!-- #19 -->
    Valószínűleg a CCT/állapotjelző LED munkája (D16); a repó utolsó firmware-commitja 329cce1 (10-11).
  - [ ] `tools/serial_log.py`: ne resetelje a C6-ot porton nyitáskor <!-- #13 -->
  - [ ] HA: futás közben hozzáadott endpoint tesztje (matterjs-server #1016); Matter-színmód (HS/XY) az RGB-csoportokhoz <!-- #12 -->
  - [ ] CCT firmware (D16) a breadboardon (`cp-03-cct-szalag` javaslat); 16 W/m a két szín együtt vagy külön? <!-- #11 -->
  - [ ] Firmware később (L433; a meglévő Nucleón / ST-Linkkel kezdhető – D85): LED-modul (önteszt, árammintavétel, 15 A-es korlát (D84), DAC-küszöb, <!-- #10 -->
        kiégett biztosíték, prémium halványítás kis fényerőn is – D92), csatorna-csoportok → Matter-lámpák; modul-protokoll + bootloader; vezérlő: V_BUS-kezelés
  - [ ] Modul-protokoll specifikáció (CAN-azonosítók, regisztertábla, UID-címkiosztás, heartbeat) – a dolgozatba is <!-- #34 -->
  - [ ] STM32L433 alap a Nucleón: CubeMX, can_hw / pwm_hw / flash_hw <!-- #35 -->
  - [ ] Vezérlő (C6): TWAI/CAN + Matter-híd (bridged endpointok a modulokhoz), V_BUS-kezelés <!-- #36 -->
    - [x] CAN-teszt valódi modullal: a vezérlőn JP2/JP3 (Balázs), LED-modul + modul-stm32 firmware
    - [x] W5500: a mag nem indul (MISO alacsony, VERSIONR 0) – GND/AVDD forrasztás, XO szkóppal; halasztva
    - [ ] vezerlo-c6: on_relay_status bekötése (a Matter OnOff kövesse a modul tényleges reléállapotát – reteszelés/időkorlát után most téves)
    - [ ] vezerlo-c6: bemeneti események naplózása + list: bemeneti állapot, HDC3020-érték; Temperature/Humidity Sensor endpoint
    - [ ] vezerlo-c6: a POST CAN self-testje modullal a buszon hibát ad (1/10, 0/10) – a forgalmat tűrő önteszt
    - [x] Thread: a vezérlő nem csatlakozik a HA hálózatához (saját partíció leadere) – BR / antenna ellenőrzése
    - [ ] LED-modul: holtidő kalibrálása szalaggal (javaslat dead ~8–10 lépés), fázistolás (D99) és túláram-lekapcsolás (D53) szkóppal, blokkbiztosíték-figyelés (D65)
    - [ ] Matter-elnevezési konvenció (jegyzet): hogyan jelenjenek meg az eszközök a HA-ban – pl. vezérlőszám–modulszám–csatorna; most: »LED CH3-4 CCT (node 3)«, »relé K3 (node 4)«, »ajtó IN1 (node 5)«
  - [ ] CAN-bootloader (firmware-frissítés a buszon) <!-- #37 -->
  - [ ] Relé- és bemeneti modul firmware <!-- #38 -->
  - [ ] Vezérlő (C6): flash 4 → 8 MB (N8), partíciótábla: hely a modulok firmware-képeinek (a dolgozat C3-a erre épít) <!-- #39 -->

## Hol mi van
- `DONTESEK.md` – döntésnapló, D01–D125 (a 2026-10-14-i számozás-összefésülés a fejlécben)
- `MODULMAG-SPEC.md` – a modulmag kapcsolási specifikációja (táp a buszról, STM32L433, izolált CAN, busz, HW-ID, lábkiosztás, BOM)
- `VEZERLO-SPEC.md` – a vezérlő kapcsolási specifikációja (táp + USB, LMR33630, LM66200, TPS2595, C6, W5500, CAN, USB-C, BOM)
- `SAMPLE-KERESEK.md` – sample-lista gyártónként + ami kézben van + amit meg kell venni
- `NYAK-ELOKESZITES.md` – rajz/layout előtti teendők, mechanika, 4 réteg
- `UTEMTERV.md` – napra bontott ütemterv a NYÁK-rendelésig (10-14 → 11-05), pipálható
- `V2-OTLETEK.md` – a v1-ből kihagyott ötletek
- `../kutatas/hatter-jegyzetek.md` – a 2. fejezet (háttér) kutatási jegyzetei forrásokkal (történet, Matter, Thread, 802.15.4)
- `NAPLO.md` – a helyi Claude Code munkanaplója · `../konzultacio/` – a konzulensnek szóló válaszok, jegyzetek
- `beszelgetesek/` – a claude.ai chatek jegyzetei (csak ha a téma előkerül); legutóbbiak: `2026-10-14-alkatreszkeszlet-p78e05.md`,
  `2026-10-14-vezerlo-spec.md`, `2026-10-21-alkatreszkeszlet-2.md` (benne „D74” = a mi D78-unk)
- `../matter-tanulasi-terv.md` – 4 órás Matter labor terv (klasszikus ESP32-re készült, a C6-ra igazítani)

## Kész

- [x] **NYÁK-ok (11-03):** ✅ **LED-modul huzalozva és átnézve** (D98, D99: F201 20 A, FET-hűtés In2 + B.Cu, C203 low-ESR, réz drót a nagyáramú <!-- #1 -->
      utakra – beültetéskor); **vezérlő:** F8 ✅ (11-03: az R7 kikerült, a C1/C2/C53/U2 a +24V_P-n), blokkokba rendezve (D101), **huzalozva és átnézve, feliratokkal – a konzulensnek elküldve 11-06 (D102)**; **relé: huzalozva (D103 – a K1/K3/K4 COM-ja alul 1,5 mm²-es dróttal)**; korábban: a C105 és a J4 kézzel helyezendő (a J4
      elhagyható), a D107/R117 (D96) a COM mellett; **mind a négy NYÁK rendelhető (D106, 11-08 – Pali átnézése után; Gerber: `gen/gyartas.sh` → `out/gyartas/`)**; **bemeneti (D100): huzalozva (D104 – az R390 1 mm-rel lejjebb; az ESD-k az MCU mellett, v2-ben a csatlakozókhoz)**; **D105:** furatos mérőpontok, a bemenetin 4 × M3 rögzítőfurat – **a vezérlő, a LED és a relé rögzítése a 3D-nyomtatott dobozban: döntésre vár**.
- [x] **Sample-kérések:** TI-kérelem elküldve (11 típus, `SAMPLE-KERESEK.md`); ha a TI elutasít: LMR36015 és W5500 megvenni <!-- #4 -->
- [x] 4 rétegű NYÁK ára a JLC-ajánlatkérőben (D42); stencil <!-- #7 -->
- [x] **Beszerzés (D85 – legolcsóbb):** minden az LCSC-ről, a JLC-s NYÁK-rendeléssel együtt – 97 tétel, ~17,5 eFt ÁFA-val (11-02); <!-- #8 -->
      kosár: `hardware/bom/lcsc-kosar.csv` (lista: `beszerzes.csv`, `gen/beszerzes.py`); házak később (~8 eFt, Hestore); TI-rendelés 8;
      fiók-érzékelők (AH1911 / reed) később; **a LED-modul blokkbiztosítékaiból (F202–F204, NANO² 2410) többféle érték** – a kosárban
      most csak 4 × 10 A (0451010.MRL); mellé pl. 4 A (0451004.MRL), 8 A (0451008.MRL) és a 10 A-es csatornához 15 A (0451015.MRL) – a szalag ≤ a biztosíték 75 %-a (D99)
- [x] NYÁK: rajzok ✅, szabályok + elrendezés mind a négy lapon ✅ (D86, D87 – vezérlő: U4 a jobb élen, buckok a TI-ajánlás szerint); **huzalozás (Balázs): a LED-modul kész (10-27, kézi – D67)**, **a vezérlő (D102) és a relé (D103) kész (11-06)**, **a bemeneti (D104) is kész (11-06)**; rendelés 11-05 helyett, amint mind a négy átnézve (D97) <!-- #9 -->
- [x] **Commit:** a 11-06 óta nem commitolt hardvermunka (mind a négy NYÁK, BOM-ok, gen-szkriptek, D105–D114, ATTEKINTES/SAMPLE-KERESEK) <!-- #18 -->
  Új: hardware/gen/torzsrol.py, kiontes.py, hardware/bom/lcsc-kosar-2026-11-11.csv, lcsc-potlas-2026-11-11.csv. Utolsó commit: 02df011 (11-06). A két szakdolgozat-main munkamenet is commitolatlanul hagyta.
