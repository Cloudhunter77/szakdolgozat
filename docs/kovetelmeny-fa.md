# Követelményfa (munkaanyag, Balázzsal közösen rendezve)

Forrás: `kovetelmenyek-gyujtes.md`. Egy elem több szülő alatt is szerepelhet (nem szigorú fa).
A számok a rendezés köreinek sorszámai.

## Felső szint
- **A** Olcsó
- **B** Kompatibilis, gyártófüggetlen
- **C** Könnyen üzembe helyezhető és bővíthető (3. kör: a „moduláris” megoldás, nem követelmény → C1;
  az „üzembe helyezhető” a hálózat, a párosítás és a modul-felismerés oldala, a fizikai beépítés a G)
  - **C1** Modulra bontás – #4; közös modulmag (D25); több bemenet → még egy modul a láncon, nem bővítő (D48);
    a vezérlő a lánc végén és közepén is lehet, 2 átmenő XH (D49, D58)
  - **C2** Automatikus csatlakozás – #5, #7, #10 (a modul leírja magát → a vezérlő tudja, milyen endpoint kell), #6
  - **C3** Egy helyről karbantartható – #9 (firmware a buszon, D20); diagnosztika a regisztertáblából
    (hőmérséklet, hibák, HW/FW-verzió – #10)
- **E** Megbízható, jó minőségű működés (az E és a H összevonva)
  - **E1** Egy rész kiesése nem állítja le a többit (modul, busz, vezérlő, HA vagy internet) – #6, #11, #12, #14;
    a busz túléli a zárlatot és a félredugást (eFuse, D71); EMC: zavarok mellett is működik, és nem zavar mást
    (olcsó tervezési eszközök, méréses megfelelés nincs – D24)
  - **E2** Azonnali reakció – #8
  - **E3** Jó minőségű kimenet – PWM > 20 kHz: nem hallható, kamerán sem villog (D17); sima halványítás kis
    fényerőn is, bekapcsoláskor nincs villanás (D92)
  - **E4** Hibafelismerés, öndiagnosztika – a modul a saját lapján észleli: kiégett biztosíték, átütött FET,
    hiányzó szalag (D65), hőmérés (MCP9701A), V_BUS és VIN mérése. Határ a C3-mal: az E4 az észlelés
    (hardver, önteszt), a C3 az, hogy ez egy helyről látható (regisztertábla) – a regisztertábla köti össze
- **F** Biztonságos
- **G** Beépíthető
- **I** Megvalósítható a határidőig

## Általános funkcionális követelmények (2. kör)
| # | Követelmény | Hová |
|---|---|---|
| 1 | Szabványos Matter-protokoll, Home Assistant | B |
| 2 | Thread, Wi-Fi vagy Ethernet kapcsolat | B, C |
| 3 | Ethernet a NYÁK-on, opcionálisan beültetve | B, A |
| 4 | Egy node = vezérlő + láncra fűzött modulok, egy modul = egy feladat | C1 |
| 5 | Új modul újrapárosítás nélkül jelenik meg | C2 |
| 6 | Kiesett modul: „nem elérhető”, az automatizálások megmaradnak | C2, E1 |
| 7 | Automatikus címkiosztás a modul UID-jával | C2 |
| 8 | A modul magától jelez eseményt, nem kell lekérdezni | E2 |
| 9 | Modul-firmware frissítése a buszon | C3 |
| 10 | Egységes regisztertábla (a modul leírja magát) | C2, C3, B |
| 11 | Kiesésnél a modul tartja az állapotát, a vezérlő visszaküldi | E1 |
| 12 | Teljes áramszünet után a Matter szerinti viselkedés | E1, B |
| 13 | Bekapcsoláskor minden kimenet KI | F (az E3 villanásmentessége külön levél) |
| 14 | Helyi logika, internet és HA nélkül is működik | E1 |
