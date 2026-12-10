# Munkanapló (helyi Claude Code)

Minden érdemi munkamenet végén egy bejegyzés, **a legújabb felül**. Rövid legyen: mit csináltunk, mi lett
az eredmény, mi maradt nyitva. Ha közben döntés született, az a `DONTESEK.md`-be kerül; ha változott az
állapot vagy egy nyitott kérdés, frissítsd az `ATTEKINTES.md`-t is. A naplózás is módosítás → előtte kérdezz.

Sablon:
```
## ÉÉÉÉ-HH-NN – rövid cím
- Csináltuk: …
- Eredmény: … (commit/tag: …)
- Nyitott: …
```

---

## 2026-12-09–11 – Thread/HA a modulokkal, a LED-modul áramkorlátja javítva, fázistolás és kis fényerő mérve (#36)
- Csináltuk: a vezérlő Threaden a HA-ban a LED- és a relémodullal (12-09); Matter-nevek a modulkimenet szerint; a LED-modul
  mérése és a HDC3020 a vezérlő konzolján; bemeneti napló; a gomb/kapcsoló/ajtó alapból LOW = aktív (az `inv:0` nem kell).
- Mérés (12-10–11, multiméter + szkóp, `docs/meresek/2026-12-10-led-modul-arammeres.md`, `…/2026-12-11-led-modul-fazistolas/`):
  a modul árammérése pontos és átlagot mér; a korlát hibája az előrecsatolásban volt (önteszt-csúcs CH_MAX) → javítva,
  limit:1000 → 980 mA / 1 A. Fázistolás (D99): CH6 ≈ 27 µs-mal a CH1 után (2/3 periódus), blokkon belül CH1 elején / CH2
  végén. Kis fényerő: 1-es szinten is egyenletes fény (`dead:8`). Hőmérő (MCP9701A) beültetve: 29,0 °C.
- Tanulság: a `ms.sh` a chip-azonosítót ellenőrzi, a modul típusát nem – a relére is felment a LED-firmware (a HW-ID-
  ellenőrzés miatt a kimenetek tiltva maradtak); visszaflashelve.
- Eredmény: commitok 5fffd80 (LED-korlát), e6b4792 (vezérlő).
- Nyitott: a LED-modul ki-/bedugásakor a vezérlő brownout miatt újraindul (24 V-on is; az állapot megmarad – D22) → szkóppal;
  `on_relay_status` (a reteszelt K3+K4 a HA-ban mindkettő BE); POST CAN-önteszt; holtidő végleges értéke.

## 2026-12-04–08 – Vezérlő beültetve, a három modul felprogramozva és CAN-on tesztelve (#36, #35, #38)
- Csináltuk: D146 (a blokkbiztosíték-korlát RMS-árammal, a122098); a vezérlő RGB LED-je Matter-lámpa, a HA-figyelő prioritása 1
  (76a6734); a relé- és a bemeneti modul STM32-firmware-e (relay/, input/, HDC3020, közös board/adc_hw.c – 2ff4e13); az 5. fejezet
  firmware-ábrái (firmware.py → drawio) és egy F2-ötlet (beállítások mentése) commitolva. Balázs telepítette az ARM-fordítót és az
  stlink-toolst; a Nucleo ST-Linkjével mindhárom modul felprogramozva (`ms.sh flash <led|rele|bemeneti>`, chipid-védelemmel).
- Eredmény (hardver): vezérlő: W5500 él (VERSIONR 0x04), CAN-önteszt 10/10; LED-modul: CAN → cfg → Matter-szint → PWM a gate-en
  (127 → 18 %, 30 → 0,57 µs, 10 → 165 ns; szkópképek: `docs/meresek/2026-12-08-led-modul-gate/`); relé: Matter-parancsra kattan,
  a K3–K4 reteszelés működik; bemeneti: fut, a HDC3020 mér (24,3 °C / 18 %); a fordított polaritás a Q201 miatt nem okozott kárt.
- Tanultuk: **CAN-lezárás nélkül egy modullal véletlenül megy, a 24 V-os terhelésnél már nem** (REC 128, 0 vétel) – mindkét végen
  120 Ω; az L4 első flashelés után a „flash üres” jelző (PEMPTY) miatt a ROM-bootloadert indítja → egyszer áramtalanítani; a
  libboard.a-ból a newlib üres `_write`-ja linkelődött volna (printf semmit nem írt volna) – javítva; szalag nélkül a drain RC-vel
  fut fel (C224 + 10 k), a kitöltést a gate-en kell mérni.
- Nyitott: a vezérlő nem köti be az `on_relay_status`-t (a Matter-állapot reteszelés után téves); a bemeneti események nem
  láthatók (nincs napló / `list`), nincs hőmérséklet-endpoint; a POST CAN-self-test modullal a buszon hibás; ~~Thread: a vezérlő
  saját partíciót hoz létre, a HA nem éri el~~ (12-09: Threaden a HA-ban, a LED- és a relémodullal); holtidő szalaggal; fázistolás és túláram-lekapcsolás szkóppal; push.

## 2026-11-29–30 – A vezérlő élesztése, Matter-híd a HA-ban, a LED-modul STM32-firmware-e (#21, #36, #39, #35)
- Csináltuk: élesztő firmware az első vezérlőhöz (`firmware/vezerlo-hw`, `vezerlo-teszt`, 8711b95): USB-ről él, V_BUS 5,1 V, flash 8 MB;
  a W5500 magja nem indul (halasztva), a CAN a JP2/JP3 nélkül nem tesztelhető. A Matter-híd (`firmware/vezerlo-c6`, D135) virtuális
  LED-modullal (`sim led`) **a HA-ba párosítva**: mindhárom lámpa (CCT, RGB HS/CT, egyszínű) vezérelhető, a D22 visszaállítás és a D132
  HA-figyelés működik; kék villanás parancsra. 8 MB-os flash-kiosztás (D137) törlés és újrapárosítás nélkül. A LED-modul STM32L433-as
  hardverrétege (`firmware/modul-stm32`, 8b339fb) – még nincs lefordítva.
- Javított hibák: `pdMS_TO_TICKS(5) = 0` (100 Hz-es tick → busy loop, watchdog); az IDF 5.5.5 TWAI-meghajtójának adási versenyhelyzete
  (assert) → saját TX-sor; az endpointok visszaállítása csak az `esp_matter::start` után megy; a HA a `CurrentHue`-t írja, nem az
  `EnhancedCurrentHue`-t; a saját konzolparancsok felső szintű `esp_console`-parancsok (a CHIP shell a `matter …` alatt).
- Tanultuk: **párosítás közben ne nyisd meg a soros portot** (a C6 újraindul → csak a Google-fabric marad, „error code 1”); RAM
  párosítva 3 endpointtal ~169 KB szabad, ~5 KB/endpoint.
- Nyitott: a `gcc-arm-none-eabi` + `stlink-tools` telepítése (Balázs, sudo), utána a `modul-stm32` fordítása; a LED-modul beültetése és
  élesztése; JP2/JP3 a vezérlőn; R1 / B1 (a relé- és a bemeneti modul javaslatai); W5500; push.

## 2026-11-23–25 – Követelményfa kész, a 3.1 Követelmények megírva (#29)
- Csináltuk: a fa F, G, A, B, I ága (D120–D122), átbetűzés A–G-re (D123); az ábra szkripttel (`dolgozat/figures/kovetelmenyfa.py` →
  `kovetelmenyfa.drawio`, 8 lap: teljes fa + 7 ág; export `make abrak`, draw.io flatpak `--user`); a 3.1 szövege: Balázs vázlatából az A,
  a B–G Claude-tól Balázs utasításai szerint; a dolgozatban típusszám helyett funkciónév (memória).
- Döntések: D124 – a PWM frekvencia-ditheringje kimarad (a D24 csak részben módosult); D125 – a LED-önteszt egy csatorna első
  felkapcsolásakor fut, nem induláskor; a modulonkénti követelmények nem a fába, hanem a hardverfejezetbe kerülnek (paramétertábla).
- Tanultuk: a `make` és a `make watch` ne fusson egyszerre ugyanabba a `build/`-be (a „BibTeX-hiba” ebből jött); a 0,5 m-es lánc
  csak feltevés volt, a V_BUS esése kb. 3 m-t engedne; a „≤ 100 W/ág” csak telepítési javaslat (a lap 10 A/csatorna, 15 A össz).
- Új feladat: #39 – a C6 flashe 8 MB-ra + partíció a modulképeknek (a dolgozat C3-a erre épít).
- Nyitott: a 3.2–3.5 (architektúra-blokkdiagram, busz, azonosítás, döntések); a 02-hatter Thread-szakasza (`\label{sec:thread}` már ott);
  a 2026-os uniós vámszabály forrása (A1, TODO); fotó a prototípusról (G4, TODO); a C2 HA-tesztje (#12).

## 2026-11-22 – Követelményfa: a C és az E ág, az ábra (#29)
- Csináltuk: grilling-körökben a fa C és E ágának átrendezése (D119): C = „Könnyen üzembe helyezhető és bővíthető”
  (C1 Modulra bontás, C2 Automatikus csatlakozás, C3 Egy helyről karbantartható); E1–E4 (kiesés-tűrés + EMC, azonnali
  reakció, minőségi kimenet, hibafelismerés/öndiagnosztika); a #13 fő helye az F; a 2. kör táblázata átsorolva.
- Eredmény: `docs/kovetelmeny-fa.md`, `dolgozat/figures/kovetelmenyfa.drawio` – az ábrán a gyerekdobozok a szülő alatt,
  egymás alatt (így a 7 ág egy oldalon elfér); draw.io-ban még nincs megnézve.
- Nyitott: az F ág (tűz- és érintésvédelem: D30, D62, D76–D78, #13), utána G, A, B, I; az ábra exportja a LaTeX-be.

## 2026-11-22 – Dolgozat: írásmód, követelménygyűjtés, követelményfa
- Csináltuk: D118 (a szöveget Balázs írja, Claude csak kérésre; a D117 félreértés volt); a fejezetek alpontjai törölve,
  csak a 7 fejezetcím maradt; LaTeX-szintaxis és fordítás (`make watch`, CLion + TeXiFy; a CLion lassúsága: az egész
  `~/dev` volt megnyitva).
- Eredmény: `docs/kovetelmenyek-gyujtes.md` – Balázs követelményei D-számokkal, (B) = saját kérés; `docs/kovetelmeny-fa.md` –
  a követelményfa: felső szint A, B, C (C1–C3), E (E1–E4, az E és H összevonva), F, G, I; a 2. kör (1–14) besorolva.
- Nyitott: a fa 3. köre (15–32: LED-, relé-, bemeneti modul) – a javaslatok a chatben voltak, Balázs még nem válaszolt;
  utána táp/busz, mechanika, projekt. `docs/konzultacio/2026-11-15-fejezetlista.md`: Claude vázlata, megtartás vagy törlés nyitott.

## 2026-11-22 – 2. fejezet (háttér): kutatás és forrásgyűjtés (#28)
- Csináltuk: kérdés–válasz kutatás forrásokkal az okosotthon történetéről (Drebbel ~1620, Johnson 1883, Butz 1885, Chronotherm 1935, ECHO IV 1966, X10 1975, NAHB 1984, KNX, Z-Wave, Zigbee 2004, Nest 2011, Matter 2022), ötletlisták a Matter, a Thread és az IEEE 802.15.4 tárgyalásához.
- Eredmény: `docs/kutatas/hatter-jegyzetek.md` (idővonal, források, érdekességek, nyitott pontok); Balázs megírta a `02-hatter.tex` elejét (okos-definíció → termosztát → X10 → KNX/Z-Wave/Zigbee → Matter, adatmodell).
- Nyitott: a `02-hatter.tex` két szakmai javítása (NTC-termisztor, „elektromos termosztát”) a szerkesztő mentése miatt elveszett; „▎” karakterek; Z-Wave „első” pontatlan; a BLE nem üzemi Matter-közeg; linkek → `\cite` + bib; a ScienceDirect-cikk adatai hiányoznak. Következő: Thread-alfejezet (802.15.4 → 6LoWPAN → mesh → border router).

## 2026-11-13 – Lezárt feladatok
- Lezárva: #1 **NYÁK-ok (11-03):** ✅ **LED-modul huzalozva és átnézve** (D98, D99: F201 20 A, FET-hűtés In2 + B.Cu, C203 low-ESR, réz drót a nagyáramú – Mind a négy NYÁK huzalozva, átnézve és megrendelve (D106, JLC W2026111100140737)
- Lezárva: #4 **Sample-kérések:** TI-kérelem elküldve (11 típus, `SAMPLE-KERESEK.md`); ha a TI elutasít: LMR36015 és W5500 megvenni – Elavult: a beszerzés a #17-ben (TI-jegy CS3690852, LMR36015F az LCSC-kosárban – D113)
- Lezárva: #7 4 rétegű NYÁK ára a JLC-ajánlatkérőben (D42); stencil – A 4 rétegű NYÁK + stencil megrendelve a JLC-n (0,63)
- Lezárva: #8 **Beszerzés (D85 – legolcsóbb):** minden az LCSC-ről, a JLC-s NYÁK-rendeléssel együtt – 97 tétel, ~17,5 eFt ÁFA-val (11-02); – Elavult: az LCSC-beszerzést a D111–D114 és a #17 viszi tovább
- Lezárva: #9 NYÁK: rajzok ✅, szabályok + elrendezés mind a négy lapon ✅ (D86, D87 – vezérlő: U4 a jobb élen, buckok a TI-ajánlás szerint); **huzalozás (Balázs): a LED-modul kész (10-27, kézi – D67)**, **a vezérlő (D102) és a relé (D103) kész (11-06)**, **a bemeneti (D104) is kész (11-06)**; rendelés 11-05 helyett, amint mind a négy átnézve (D97) – Mind a négy NYÁK kész és megrendelve (D102–D106)
- Lezárva: #18 **Commit:** a 11-06 óta nem commitolt hardvermunka (mind a négy NYÁK, BOM-ok, gen-szkriptek, D105–D114, ATTEKINTES/SAMPLE-KERESEK) – A hardvermunka commitolva: 58d9739 (NYÁK-ok, BOM, gen-szkriptek) + 4e5fa9b (kontextus D105–D115)
- Lezárva: #19 **matter-c6 firmware:** a 10-11 óta nem commitolt módosítások (app_driver.cpp, app_main.cpp, app_priv.h, új status_led.cpp/.h) – commit vagy eldobás – Commitolva: 0005079 – CCT-szalag (D16) + WS2812 állapotjelző; hardveren még nem tesztelve, tag nincs
- Lezárva: #25 LaTeX-környezet: a kari sablon a dolgozat/-ba, TeX Live telepítése, első PDF build – LaTeX-környezet kész: BME VIK sablon a dolgozat/-ban, TeX Live telepítve, címlap kitöltve, fejezetváz (01–07), make → szakdolgozat.pdf (99a0898); MI-napló: dolgozat/MI-HASZNALAT.md (D116)

## 2026-10-22 → 10-28 – Beszerzés, layout, a LED-modul huzalozásának átnézése, konzulensi visszajelzés, konzultáció-előkészítés
- Csináltuk:
  - D84–D85: legolcsóbb beszerzés (LCSC-kosár a JLC-rendeléshez), megszűnt FET-ek pótlása; D86–D88: JLC-szabályok, via-méretek,
    modulmag-blokk, elrendezés; D89: HW_REV a modul lapján;
  - a LED-modul kézi huzalozásának átnézése, szitanyomat-feliratok (`gen/felirat.py`), maszknyitás a nagyáramú sávokon
    (`gen/maszknyitas.py`, D82);
  - Pali visszajelzése → D90 (NRST-felhúzás, ferritek és a felesleges D7/R31/D100 törölve, tápszimbólumok, rajzi átrendezés –
    `gen/schedit.py`), PDF 10-27; D91: táp-sávok min. 0,2 mm a DRC-ben, a fő áramutakat a `gen/aramut.py` nézi (az
    `ellenorzes.py` 6. lépése); a lapok ellenőrzése a Gainta D4MG rajzából (`NYAK-ELOKESZITES.md`);
  - 10-28: Pali kérdéseinek egyenkénti átbeszélése a konzultáció előtt – válaszok és nyitott kérdések:
    `docs/konzultacio/2026-10-27-valaszok.md`; D92 (prémium halványítás kis fényerőn is).
- Eredmény: commitok 2074b1b, fddd137 (10-27) és a mai; LED-modul: bekötetlen 0, rajz ↔ NYÁK eltérés 0, a DRC-n csak szitanyomat-
  figyelmeztetés, 1 lógó +3V3-csonk (R6 mellett, törölni) és 2 termikus via.
- Tanultuk:
  - a LED-modul GND_IN-szakadásakor a szalag árama az R293-on, majd a D5-ön át a V_BUS felé keres utat (a V_BUS ~7 V-ra is
    felmehet, a többi modul LDO-ja 6,5 V-ig bírja) → a LED-modul busz-oldali leválasztásának javaslata (ISO1042 + B0505S-1WR3);
  - a bemeneti csillapító elkónál az ESR számít (√(L/C) ≈ 0,4–0,6 Ω), a „low-ESR” félrevezető; az R7 10 Ω-os opciója a központi 5 V
    óta használhatatlan (12 V-on ~10 V esne rajta) – helyette 0,5 Ω lehetséges;
  - W5500 vs. W6100: az ESP-IDF mindkettőt MACRAW módban hajtja (az IPv6-ot a lwIP adja), a W5500 az IPv6 multicastot mindig
    átengedi (a Matter mDNS-éhez jó), a W6100 lábkiosztása más és a meghajtója 2026-os → marad a W5500;
  - fázistolt PWM-nél a COMP2-küszöb zárlati szint (a csatornák átlapolódnak), a 15 A-es korlát a firmware dolga; a frekvencia-
    dithering csak minden időzítőn egyszerre (különben lebegés); az árammérés ~16 mA / lépés, nullpont-kalibrálással ~±30 mA.
- Nyitott: a konzultáció döntései (`ATTEKINTES.md` teendői: LED-leválasztás, U2 60 V / R7 0,5 Ω, relé-Zener, bemeneti felhúzás,
  R207 1 kΩ, rajzi megjegyzések, többféle blokkbiztosíték); a vezérlő huzalozása; egy D4MG ház lemérése; rendelés ≈ 10-30/31.

## 2026-10-20 → 10-22 – Konzultáció utáni átdolgozás, NYÁK-előkészítés, L433-váltás, éjszakai ellenőrzés
- Csináltuk:
  - D71 (központi 5 V, közös föld, 12–26 V, HW-ID 16 sáv) mind az öt lapon;
  - D72 (W5500 a WIZnet-referencia szerint), D73 (Gainta D4MG, 86,5 × 68 mm), NYÁK-előkészítés (`gen/pcbgen.py`);
  - szakértői átnézés → D74–D77 (busz-GND R, CAN-fojtó, TVS-ek, bemenetvédelem, 230 V és antenna tiltott területei);
  - alkatrészkészlet-patch (claude.ai) → **D78–D80**: modul-MCU **STM32L433RCT3** (lábkiosztás: VIN_SENSE PB1, LED: TIM15/TIM16,
    I_SENSE PA3), modul-transceiver **SN65HVD230**, **N-FET a GND-ágban** mindhárom 24 V-os lapon, MCP9701A, zöld táp-LED a +5V-ról,
    2 oz a LED-/relémodulon, csavaros sorkapocs a LED 20 A-es útján, marad az AP2112K (a TC2117-nek tantál kellene);
  - éjszakai ellenőrzés: új `gen/ellenorzes.py` (ERC, láb ↔ pad, modulmag, CubeMX ↔ rajz ↔ L433-adatbázis, CubeMX fejsoros
    kódgenerálás, polaritásvédelem, NYÁK ↔ rajz, DRC, elavult szövegek), `gen/bom.sh` (darabjegyzék laponként);
    a CubeMX-projektek L4-es szintaxisra javítva (ADCx, DAC/COMP-csoport, TIM16 bekapcsolás, ADC-órajel);
  - komponenslista a konzulensnek (`docs/komponenslista.md`, a netlistákkal gépileg összevetve), PDF: `hardware/out/kapcsolasi-rajzok-2026-10-22.pdf`.
- Eredmény: 0 hiba az ellenőrzésen (csak szitanyomat-figyelmeztetés); a CubeMX mindhárom modulra minden perifériát generál.
  10-22 reggel, újabb teljes ellenőrzés: a NYÁK-footprintek UUID-útvonala egyik rajzi szimbólumra sem mutatott (a generátor
  minden futáskor új, véletlen UUID-t adott) → a szimbólum-UUID most a projekt + hivatkozási jel alapján stabil, a többi elemé
  laponként sorszámból képzett (két generálás bájtra azonos); a NYÁK-ok újragenerálva, mind a 581 footprint a szimbólumára mutat;
  az ellenőrző ezt is figyeli. Költségbecslés után (~140–220 e Ft/készlet): **D82 – 1 oz + fedetlen, utólag ónozott sávok** a 2 oz helyett.
- Tanultuk: az L4-es .ioc-ban az ADC-lábak megosztott jelként (ADCx) kellenek, és az ADC-órajel nélkül a CubeMX nem generál;
  a TPD4E05U06 letörése (6,4–8,7 V) az 5 V-tűrő láb határa körül van → D81 javaslat.
- Nyitott: huzalozás (Balázs, 10-26-ig); a D81 elvetve (marad a TPD4E05U06, 12/24 V-hoz osztó), a relékimenet 5,08 mm-es THT a készletből (D83);
  firmware-munkamenetnek: CCT_MAX_SUM 1.0-ra (D16 tisztázásáig), status_led.* commit; rendszer/kurzus artifact frissítése L433-ra.

## 2026-10-14 → 10-19 – Kapcsolási rajzok KiCad-ben (mind az öt lap), TI-kérés
- Csináltuk: grill-döntések D62–D67; Python-generátor (`hardware/gen/`) → relé-, LED-, bemeneti modul, vezérlő,
  modulmag hierarchikus lapként; mind az öt lap vezetékes, blokkos elrendezése; netlista-összevető (`gen/netcmp.py`,
  alap: `hardware/out/*.before.net`); KiCad MCP Pro telepítve (uvx, helyi scope), vizuális QA alapján olvashatósági
  javítások; TI sample-kérés + TI-rendelés leadva (10-19, Chrome-ban kitöltve); konzultációs összefoglaló (artifact).
- Eredmény: ERC 0 mindenhol (relé: 4 lib_symbol_mismatch elfogadva), a bekötés az átrendezés előttivel azonos
  (commitok: 59316b7, 5345f48).
- Tanultuk: az MCP `sch_visual_qa` „symbol_overlap” jelzései többnyire formaiak (tápszimbólum a láb végén, szomszéd
  alkatrész, többegységes U9) – képen (PDF → PNG) érdemes ellenőrizni; a generátor felülírja a kézi elrendezést (→ D67).
- Nyitott: lapról lapra átnézés a spec szerint (10-21 lezárás); DIN-ház; CubeMX; W5500 + C6 breadboard-teszt;
  többi sample-kérés (10-22); a KiCad MCP írható módja csak Claude Code újraindítás után él.

## 2026-10-11 – Bemutató után: architektúra behúzva, STM32 azonosítva
- Csináltuk: a claude.ai-ból jött bundle (D15–D25, node/modul architektúra, 2 chat-jegyzet) behúzva és pusholva;
  a lejárt GitHub token megújítva (`gh auth login`); a modul MCU azonosítva.
- Eredmény: modul MCU = STM32F303RET6 (8 db, van bxCAN) → a CAN-busz marad (D19, D26); D04 elvetve;
  a `matter-c6/CLAUDE.md` következő fázisa a Matter-híd (D21).
- Nyitott: sample-kérések; modulmag kapcsolási rajz (EDA program még nincs eldöntve); lábkiosztás ellenőrzése az
  adatlapból (F303 ↔ G431, AN5093); a HA dinamikus endpoint teszt a DevKiten.

## 2026-10-09 – Matter over Thread: első build és párosítás HA-ba
- Csináltuk: projekt kontextus commit; ESP-IDF v5.5.5 setup; Matter build (hiányzó `common_macros.h` pótolva);
  erase + flash; párosítás a HA appból (Android).
- Eredmény: a C6 Thread routerként a hálón, két fabricben: Google (fabric 1) + HA (fabric 2); a board LED-je
  HA-ból vezérelhető (ki/be, fényerő); BOOT gomb → azonnal frissül a HA-ban. Szín csak részben (piros, kék):
  a HA XY-ban küldi (`MoveToColor`), a driver ezt nem kezeli. (tag: `cp-02-matter-thread-ha`)
- Akadályok: a Developer Console integráció nem volt mentve; a HA Matter Server elutasította a teszt DAC-ot →
  „Enable test-net DCL usage”; a `mt.sh log` porton nyitáskor reseteli a C6-ot.
- Nyitott: `serial_log.py` reset-javítás; LED driver XY színmód; ModuNode endpointok (relé GPIO18, ajtó GPIO19).

## 2026-10-09 – Repó beállítás
- Csináltuk: a repó klónozása, `firmware/esphome-demo` és `firmware/matter-c6` beköltöztetése, `cp-01-esphome-demo` tag.
- Eredmény: commitok (repó váz, ESPHome demó, Matter projekt), `cp-01-esphome-demo` tag, push a GitHubra kész.
- Nyitott: Matter build + párosítás (`cp-02`)
