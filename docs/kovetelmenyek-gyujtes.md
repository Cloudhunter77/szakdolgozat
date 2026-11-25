# Követelmények – gyűjtés a dolgozathoz (nyersanyag, nem dolgozatszöveg)

Forrás: `docs/kontextus/DONTESEK.md` (D-számok), `docs/kontextus/beszelgetesek/`, `V2-OTLETEK.md`.
**(B)** = kifejezetten Balázs mondta vagy kérte (idézet vagy „Balázs döntése” a forrásban); a többit a tervezés
közben fogadta el. A `→` azt jelzi, ha a követelmény menet közben változott.

## 1. Mire legyen képes a rendszer (funkcionális)

- Egységes vezérlés a Home Assistantből / telefonról, gyártótól független szabványos protokollon: **Matter** (D09, D21)
- A node a hálózathoz **Thread, Wi-Fi vagy Ethernet** kapcsolattal is csatlakozhasson (D18, D32)
- Ethernet a vezérlő NYÁK-ján, ne külön modulként; opcionálisan beültethető (B) (D41, D45)
- **Moduláris:** egy node = vezérlő + láncra fűzött modulok, egy modul = egy feladat (LED, relé, bemenet) (B) (D18)
- Bővítés **újrapárosítás nélkül**: új modul magától jelenjen meg a HA-ban (D21)
- Kihúzott vagy kiesett modul: „nem elérhető” legyen a HA-ban, de az eszköz és az automatizálások maradjanak meg (D21)
- „Minden automatikus legyen”: címkiosztás a modul egyedi azonosítójával (UID), kézi beállítás nélkül (B) (D20)
- A modul magától jelezzen eseményt (pl. ajtónyitás), ne kelljen lekérdezni (D19)
- A modul-firmware frissíthető legyen a buszon, ne kelljen minden modult egyenként programozóval frissíteni (B) (D20)
- A modulok egységes regisztertáblával írják le magukat (típus, HW/FW-verzió, képességek, állapot, hőmérséklet, hibák) (D20)
- Állapottartás: busz- vagy vezérlőkiesésnél a modul tartsa az utolsó állapotát; a modul újraindulásakor a vezérlő küldje vissza (B) (D22)
- Teljes áramszünet után a szabványos Matter-viselkedés döntsön (StartUpOnOff; a LED-szalag KI) (D16, D22)
- Bekapcsoláskor és boot alatt **minden kimenet KI** legyen (relé, LED), firmware nélkül is (tervezési elv; D04, D17)
- Gyors demóhoz helyi (edge) logika: a döntés a node-on születik, internet / HA nélkül is működjön (D08, cp-01)

### Modultípusok
- **LED-modul**
  - szalagonként 10 A, a PWM 20 kHz felett legyen (ne hallatsszon, ne villogjon kamerán) (B) (D17)
  - 6 csatorna: 2 × RGB, 3 × CCT vagy 6 × egyszínű szalag (B) (D39 → D43)
  - össz-áram: 20 A → 15 A (D43 → D84, D99)
  - **kis fényerőn is szépen, „profi” minőségben működjön**: nincs látható lépcső, sima átmenet, bekapcsoláskor nincs villanás (B) (D92)
  - csatornánkénti áram nem kell, elég az össz-áram + a kitöltésből becsült teljesítmény (B) (D47)
  - hardveres túláramvédelem, firmware nélkül is lekapcsol (D47, D53)
  - kiégett biztosíték / átütött FET / hiányzó szalag felismerése (D65)
- **Relémodul:** 4 relé (a kézben lévő Schrack 16 A-es), 230 V-ra tervezve; csak COM + NO kimenet (D62)
- **Általános bemeneti modul**
  - ahol csak egy dolgot kell figyelni, ne kelljen nagy csatlakozó: érzékelőnként külön csatlakozó (B) (D44)
  - bemenetszám: 8 → 16 → 7, „túl nagy, legyen fele ekkora a NYÁK” (B) (D40 → D48 → D100)
  - ha több bemenet kell, még egy bemeneti modul kerüljön a láncra, ne bővítő (B) (D48)
  - általános bemenet: Hall, reed, nyomógomb, PIR, analóg jel is mehessen; 5/12/24 V-os jelhez osztó (D40, D44, D66)
  - beépített hőmérséklet- és páratartalom-érzékelő + csatlakozó külső I²C-érzékelőhöz (D40, D66)
- **Ajtóérzékelés:** Hall-szenzor + mágnes, kis fogyasztás (D05)
- Audió **nincs** a rendszerben: önálló, saját Wi-Fi-s eszköz lesz (B) (D29)

## 2. Táp és busz

- 24 V-ra tervezve (D34) → 12–26 V-os táp (12 vagy 24 V) (D71); a tápot ≤ 26 V-ra kell állítani (D57)
- Vezérlő–modul távolság legfeljebb 0,5 m, a modulok láncban, JST-csatlakozóval (B) (D18)
- A láncon csak logikai táp és kommunikáció menjen, a nagy áram (LED, relé) saját sorkapcson (D23, D28)
- **Bármelyik modul bármikor bármilyen tápra kerülhessen** (B) → galvanikus leválasztás (D28) → a prototípusban elmarad a költség miatt (B) (D35, D71) → a LED-modulon mégis leválasztva (D94)
- Központi 5 V a vezérlőről minden modulnak (a konzultáció után) (D71)
- A vezérlő USB-ről is működjön (programozás, asztali teszt), USB-ről 1–2 modult is tápláljon (B) (D58, D71)
- A vezérlő a lánc végén és közepén is lehessen (2 átmenő csatlakozó); lezárás jumperrel, ne vesszen el egy dugó (B) (D49, D58)
- A busz túlélje a félredugást és a zárlatot (eFuse, áramkorlát) (D28, D71); 24 V-os félredugás elleni védelem nem kell: „nem lesz 24 V a buszon” (B) (D55)
- A CAN-bitráta firmware-ből legyen állítható (D34)
- Fordított polaritás elleni védelem (D23, D78)
- Bővíteni csak feszültségmentesen (D77)

## 3. Mechanika, beépítés, biztonság

- DIN-sínre, elosztószekrénybe szerelhető ház (DIN 43880); a relémodul az elosztódobozba (D30, D50)
- A ház olcsó és könnyen beszerezhető legyen; minden lap 86,5 × 68 mm-es, három gyártó házába is jó (B) (D73, D100)
- Lapméret minél kisebb; 4 réteg, ha nem sokkal drágább (B) (D42)
- Tűzvédelem: biztosíték, ≤ 100 W-os LED-ágak, V-0-s vagy fém ház az álmennyezetben (D30, D76)
- 230 V-os szigetelési távolság a relémodulon (≥ 8 mm, marás) (D62, D77)
- EMC: a kereskedelmi termékek olcsó eszközeivel (fázistolás, dithering, lassított él), alkatrész csak mérés alapján (D24)

## 4. Projekt-, költség- és határidő-követelmények

- **„Legyen a lehető legolcsóbb”**, a kézben lévő alkatrészekből, ahol lehet (B) (D56, D84, D85)
- A v1 maradjon egyszerű: a fogyasztásmérés és a PoE v2-re (B) (D37)
- Védésre legalább a vezérlő + 3 modul (LED, relé, bemeneti) (B) (D25) → a fában nem követelmény (D122)
- Közös „modulmag”: egyszer megtervezve, minden modulon ugyanaz (D25)
- Határidő: NYÁK-rendelés 10-31 → 11-05 (B) (D25 → D97); beadás 2026-12-11 (D115)
- Későbbi bővíthetőség olcsón, beültetés nélküli helyekkel (LoRa, bővítő, mérőpontok) (B) (D68, D69)
- Kerti eszközhöz később LoRa; a bemutatóig nem kell működnie (B) (D68)

## 5. A bevezetőben említett, de a v1-ben nem szereplő kívánságok

- zene vezérlése → audió kikerült (D29)
- fűtés / hőmérséklet szabályozása → a bemeneti modulon csak hőmérséklet-*mérés* van, szabályozó modul nincs
- víz-, gáz- és villanyóra leolvasása → nincs rá modul; a fogyasztásmérés a relémodulon v2 (D37); a RS-485/Modbus átjáró-modul v2 (V2-OTLETEK)
