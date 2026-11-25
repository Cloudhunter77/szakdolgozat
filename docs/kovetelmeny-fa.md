# Követelményfa (munkaanyag, Balázzsal közösen rendezve)

Forrás: `kovetelmenyek-gyujtes.md`. Egy elem több szülő alatt is szerepelhet (nem szigorú fa).
A számok a rendezés köreinek sorszámai. Az ágak betűi 2026-11-23 óta A–G (D123; korábban A, B, C, E, F, G, I –
E → D, F → E, G → F, I → G; a D119–D122 még a régi betűkkel).

## Felső szint
- **A** Olcsó (6. kör). **A v1-ben:** egy node (vezérlő + LED-, relé- és bemeneti modul) ~35 eFt: alkatrészek ~18,4 eFt
  (vezérlő 9,3 – ebből az opcionális Ethernet ~2,1 –, LED 5,0, relé 1,5, bemeneti 2,6 eFt), NYÁK ~4 × 2 eFt, ház 4 × 1,9 eFt;
  a kézben lévők (3 × STM32L433, 4 relé, apróságok) nélkül, kis darabszámú áron, ÁFA-val (`hardware/bom/beszerzes.csv`, 1 USD = 360 Ft;
  JLC: D107)
  - **A1** Olcsó alkatrészek és beszerzés – a kézben lévő készletből (75 × STM32L433, Schrack relék – D78); minden egy
    LCSC + JLC rendelésben, $200 alatt (D85, D114); 1 oz réz (D82), stencil + kézi beültetés a PCBA helyett (D107); olcsó, három
    gyártótól kapható ház (D73). *Nem a fába, hanem a 4.2-be:* a CA-IS3052G a TI ISO1042 helyett (~540 vs. ~6000 Ft – D94)
    tudatos kompromisszum (beszerezhetőség, dokumentáció, tanúsítvány – egy prototípusnál nem szempont)
  - **A2** Csak az kerül rá, ami kell – opcionális beültetés: Ethernet (#3), osztók a bemeneteken (D66), EMC-footprintek
    (D24); csatornánkénti árammérés nincs, elég az össz-áram (D47); leválasztás csak a LED-modulon (D71, D94);
    fogyasztásmérés és PoE v2-re (D37)
  - **A3** Olcsó bővíthetőség – beültetés nélküli helyek, a v2 nem kér új NYÁK-ot: LoRa, bővítő, mérőpontok,
    SCT-013 jack (D68, D69)
  - **A4** Egyszer tervezve, sokszor felhasználva – közös modulmag mindhárom modulon (D25), egy NYÁK-méret
    (86,5 × 68 mm) → egy ház mind a négy laphoz (a stencil lapfajtánként más, csak egy lemezen van – D107). A G alatt is (egyszer kell megtervezni és éleszteni)
- **B** Kompatibilis, gyártófüggetlen (6. kör)
  - **B1** Szabványos okosotthon-protokoll – Matter-híd (Aggregator + Bridged Node – D21), bármely Matter-kontrollerrel
    (Home Assistant, Google, Apple) – #1, #12. **Határ:** a v1 csak Home Assistanttel tesztelve, teszt VID/PID-vel
    (0xFFF1 / 0x8000), Matter-tanúsítvány nélkül
  - **B2** Többféle hálózat – Thread, Wi-Fi vagy Ethernet (#2, #3; D18, D32)
  - **B3** Nyitott modulbusz – CAN, CANopen-fogalmakkal (D31); egységes regisztertábla (#10); MCU-független protokoll
    vékony hardverréteggel (`can_hw`, `pwm_hw`, `flash_hw`) → más is írhat hozzá modult
  - **B4** Szabványos terhelés és érzékelők – bármilyen 12/24 V-os LED-szalag (RGB, CCT, egyszínű – D43); bármilyen
    kapcsoló- vagy analóg érzékelő (Hall, reed, PIR, gomb, 5/12/24 V-os jel – D44, D66); I²C-csatlakozó külső
    érzékelőhöz (D66)
- **C** Könnyen üzembe helyezhető és bővíthető (3. kör: a „moduláris” megoldás, nem követelmény → C1;
  az „üzembe helyezhető” a hálózat, a párosítás és a modul-felismerés oldala, a fizikai beépítés az F)
  - **C1** Modulra bontás – #4; közös modulmag (D25); több bemenet → még egy modul a láncon, nem bővítő (D48);
    a vezérlő a lánc végén és közepén is lehet, 2 átmenő XH (D49, D58)
  - **C2** Automatikus csatlakozás – #5, #7, #10 (a modul leírja magát → a vezérlő tudja, milyen endpoint kell), #6
  - **C3** Egy helyről karbantartható – #9 (firmware a buszon, D20); diagnosztika a regisztertáblából
    (hőmérséklet, hibák, HW/FW-verzió – #10)
- **D** Megbízható, jó minőségű működés (a korábbi E és H összevonva)
  - **D1** Egy rész kiesése nem állítja le a többit (modul, busz, vezérlő, HA vagy internet) – #6, #11, #12, #14;
    a busz túléli a zárlatot és a félredugást (eFuse, D71 – a többi modul tovább megy; a „nem ég le” oldala az E4); EMC: zavarok mellett is működik, és nem zavar mást
    (olcsó tervezési eszközök, méréses megfelelés nincs – D24)
  - **D2** Azonnali reakció – #8
  - **D3** Jó minőségű kimenet – PWM > 20 kHz: nem hallható, kamerán sem villog (D17); sima halványítás kis
    fényerőn is, bekapcsoláskor nincs villanás (D92)
  - **D4** Hibafelismerés, öndiagnosztika – a modul a saját lapján észleli: kiégett biztosíték, átütött FET,
    hiányzó szalag (D65), hőmérés (MCP9701A), V_BUS és VIN mérése. Határ a C3-mal: a D4 az észlelés
    (hardver, önteszt), a C3 az, hogy ez egy helyről látható (regisztertábla) – a regisztertábla köti össze
- **E** Biztonságos (4. kör)
  - **E1** Érintésvédelem – a rendszer törpefeszültségű (SELV, 12–26 V); 230 V csak a relémodul kimenetén, attól
    elválasztva: ≥ 8 mm kúszóút és légköz, marás, a belső rétegeken nincs réz, a csatornák között ≥ 4 mm (D62, D77);
    a relémodul elosztódobozban (D30). **Határ:** 230 V-ra tervezve, de szabványos minősítés / mérés a v1-ben nincs
    (mint az EMC-nél, D24) – a bemutatón törpefeszültségű terheléssel
  - **E2** Tűzvédelem – rétegesen (D30): (1) biztosíték a forrás oldalán, a LED-modul blokkjain saját
    biztosíték, ≤ 10 A csatornánként, ≤ 15 A összesen (D76, D99; a ≤ 100 W/ág csak telepítési javaslat – D30), a terhelés ≤ a biztosíték 75 %-a (D99); (2) **hardveres túláram-lekapcsolás** firmware
    nélkül is (sönt → INA181 → COMP2 → TIM1/15/16 break – D47, D53); (3) firmware-hőmérés (MCP9701A). Mellette:
    FET-hűtés, réz drót a nagyáramú utakon (D99), V-0 vagy fém ház az álmennyezetben (D30)
  - **E3** Biztonságos alapállapot – bekapcsoláskor, boot alatt és firmware nélkül minden kimenet KI (#13: gate-driver
    EN lehúzva, CAN TXD felhúzva); beállítatlan HW-ID (15) → minden KI; 12 V-os tápon a 24 V-os tekercsű relé tiltva
    (VIN_SENSE – D71)
  - **E4** Védelem hibás bekötés ellen – fordított polaritás: N-FET a GND-ágban (D78); busz-zárlat és félredugás:
    az eFuse 2 A-en korlátoz, nem ég le semmi (D71; a „többi tovább működik” oldala a D1); a LED-modul leválasztva,
    a szalag árama GND-szakadáskor sem mehet a buszra (D94). **Amit a hardver nem véd, arra bekötési szabály van:**
    a táp ≤ 26 V (D57), bővítés csak áramtalanítva, egy táp csillagpontosan / 0 V egy ponton (D77), a buszon nincs
    24 V, ezért 24 V-os félredugás elleni védelem sincs (D55)
- **F** Beépíthető (5. kör)
  - **F1** Szabványos házban, elosztószekrényben – DIN-sín, DIN 43880-as forma; mind a négy lap 4 M, 86,5 × 68 mm,
    három gyártó házába is jó (Gainta D4MG, CamdenBoss CNMB/4, OKW RAILTEC C – D50, D73, D100); a relémodul az
    elosztódobozban (D30); a modulok a vezérlő mellett, legfeljebb 0,5 m-es láncban (D18). **Határ:** a követelmény
    a DIN-ház, a bemutatón 3D-nyomtatott doboz (D105) – a v1 korlátja
  - **F2** Egyszerű bekötés a terepen – felső váll: táp + busz + lezáró jumper, alsó váll: terepi csatlakozók (D50);
    sorkapcsok érvéghüvellyel (D30, D79, D84); érzékelőnként külön PH (D44); a busz (XH) és az érzékelő (PH)
    nem dugható össze
  - **F3** Beépítve is működik a rádió – fém szekrényben a -1U (külső antenna) ugyanarra a footprintre (D63),
    az antenna alatt nincs réz (D77), vagy Ethernet (W5500)
  - **F4** Beépítve is látható az állapot – állapot-LED-ek az előlapon fényvezetővel (D50), RGB + táp-LED a vezérlőn
    (D58), gate- és drain-LED-ek a LED-modulon (D65)
- **G** Megvalósítható a határidőig (6. kör)
  - **G1** Kész, ismert alapokra épül – ESP-Matter SDK kész példákkal (D02, D10); kézben lévő alkatrészek; Nucleo a
    firmware-hez a NYÁK előtt (D79)
  - **G2** Egyszerű v1 – ami nem fér bele, v2-re (D37, `V2-OTLETEK.md`); az audió kimaradt (D29)
  - **G3** Saját kézzel gyártható és beültethető – 4 réteg, SMD csak felül, stencil + reflow-kemence (D42, D107);
    a JLC szabályai szerint (D86); furatos mérőpontok az élesztéshez (D105)
  - **G4** Fokozatosan bemutatható – hardveren tesztelt checkpointok (D11): ESPHome-demó (cp-01), Matter/Thread
    HA-ban (cp-02)
  - (+ **A4** közös modulmag: egyszer tervezni és éleszteni)

## Általános funkcionális követelmények (2. kör)
| # | Követelmény | Hová |
|---|---|---|
| 1 | Szabványos Matter-protokoll, Home Assistant | B |
| 2 | Thread, Wi-Fi vagy Ethernet kapcsolat | B, C |
| 3 | Ethernet a NYÁK-on, opcionálisan beültetve | B, A |
| 4 | Egy node = vezérlő + láncra fűzött modulok, egy modul = egy feladat | C1 |
| 5 | Új modul újrapárosítás nélkül jelenik meg | C2 |
| 6 | Kiesett modul: „nem elérhető”, az automatizálások megmaradnak | C2, D1 |
| 7 | Automatikus címkiosztás a modul UID-jával | C2 |
| 8 | A modul magától jelez eseményt, nem kell lekérdezni | D2 |
| 9 | Modul-firmware frissítése a buszon | C3 |
| 10 | Egységes regisztertábla (a modul leírja magát) | C2, C3, B |
| 11 | Kiesésnél a modul tartja az állapotát, a vezérlő visszaküldi | D1 |
| 12 | Teljes áramszünet után a Matter szerinti viselkedés | D1, B |
| 13 | Bekapcsoláskor minden kimenet KI | E3 (a D3 villanásmentessége külön levél) |
| 14 | Helyi logika, internet és HA nélkül is működik | D1 |
