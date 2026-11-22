# Szakdolgozat – fejezetlista (vázlat, 2026-11-15)

Pali, ez a dolgozat tervezett felépítése. Mielőtt sokat írok, szeretném, ha ránéznél: jó-e az arány a
fejezetek között, és mi hiányzik vagy mi felesleges. A végén van néhány kérdés.

**Munkacím:** Moduláris okosotthon platform ESP32-C6 és CAN-busz alapon, Matter-integrációval
**Terjedelem:** kb. 50 oldal főszöveg (+ függelék a kapcsolási rajzokkal)
**Hol tartok:** a hardver megtervezve, a NYÁK-ok és az alkatrészek úton vannak. A Matter over Thread a
fejlesztőpanelen működik a Home Assistanttel. A modulok firmware-je és a beültetés még hátravan.

---

## 1. Bevezetés (~3 oldal)
- **Motiváció:** a kész okosotthon-eszközök többnyire egy funkciót látnak el dobozonként, és egy gyártóhoz kötődnek.
  Én egy elosztódobozba, DIN-sínre szerelhető, bővíthető rendszert szeretnék, amely szabványos protokollal
  (Matter) kapcsolódik az otthonautomatizálási szoftverhez.
- **Célkitűzés:** a feladatkiírás pontjai.
- **A dolgozat felépítése**

## 2. Háttér és kapcsolódó megoldások (~10 oldal)
- 2.1 Okosotthon-protokollok: Zigbee, Z-Wave, Wi-Fi-s eszközök, Matter; a Home Assistant szerepe
- 2.2 Matter és Thread: adatmodell (node, endpoint, cluster), híd (Aggregator, Bridged Node), párosítás;
  Thread-hálózat, border router
- 2.3 CAN-busz: fizikai réteg, arbitráció, bitráta és kábelhossz, lezárás; a CANopen fogalmai (heartbeat,
  SDO/PDO, LSS), mert a saját protokollom ezekre épül
- 2.4 A választott mikrovezérlők: ESP32-C6 (802.15.4 + Wi-Fi 6 + CAN-vezérlő, nincs Ethernet-MAC),
  STM32L433
- 2.5 Hasonló moduláris rendszerek: kereskedelmi DIN-sínes rendszerek és nyílt projektek, miben más ez

*Ábrák:* Matter-adatmodell, Thread-hálózat a border routerrel, CAN-keret felépítése.

## 3. Követelmények és rendszerterv (~8 oldal)
- 3.1 Követelmények: funkcionálisak (modultípusok, Matter-integráció, bővítés újrapárosítás nélkül) és
  nem funkcionálisak (12–26 V-os táp, bekapcsoláskor minden kimenet kikapcsolva, DIN-ház, költség)
- 3.2 Architektúra: egy node = vezérlő + láncra fűzött modulok, mindegyik modulon saját MCU
- 3.3 A modulbusz: 4 tűs JST-XH (5 V, GND, CAN), központi 5 V a vezérlőről, a LED-modulon izolált CAN,
  csillagpontos táp
- 3.4 Modulazonosítás és címkiosztás: UID, HW-ID ellenállásosztóval, modulonként egy Matter-endpoint
- 3.5 A fontosabb tervezési döntések és indoklásuk – amiket menet közben megváltoztattam, és miért:
  - miért CAN és nem I²C vagy RS-485
  - miért van minden modulon saját MCU
  - miért van az 5 V-os átalakító csak a vezérlőn (a konzultáció után változott)
  - miért izolált a LED-modul buszoldala
  - miért Matter-híd, és miért nem ESPHome

*Ábrák:* rendszer-blokkdiagram, busz-bekötés, tápellátás-vázlat.

## 4. Hardvertervezés (~15 oldal) – ezt írom elsőként, amíg friss
- 4.1 Vezérlő: tápellátás (24 V → 3,3 V és 5 V buckkal, USB-ről is működik, eFuse a buszon),
  ESP32-C6, Ethernet (W5500), CAN-transceiver, polaritásvédelem N-FET-tel a GND-ágban
- 4.2 Modulmag (minden modulon közös rész): STM32L433, LDO, izolált CAN, HW-ID, tápfeszültség-mérés
- 4.3 LED-modul: 6 csatorna low-side kapcsolással, gate driver + FET, árammérés és hardveres lekapcsolás
  (komparátor → időzítő break), biztosítékok és a 15 A-es összáram méretezése, hőmérés
- 4.4 Relémodul: 4 relé, meghajtás, 230 V-os szigetelési távolságok és marás
- 4.5 Általános bemeneti modul: 7 bemenet, bemeneti védelem és szűrés, két érzékelő-tápcsoport, beépített
  hőmérséklet-/páratartalom-érzékelő
- 4.6 NYÁK-tervezés: 4 réteg, a gyártó szabályai, nagyáramú utak (fedetlen sávok, rézdrót), elhelyezés a
  DIN-házban, gyártás és beszerzés

*Ábrák:* modulonként blokkdiagram és 1–2 kapcsolásrészlet, a NYÁK-ok 3D-képe, áramút a LED-modulon.
A teljes kapcsolási rajzok a függelékbe kerülnek.

## 5. Firmware és kommunikáció (~8 oldal)
- 5.1 A modul-protokoll: CAN-azonosítók, regisztertábla, címkiosztás, heartbeat
- 5.2 Modul-firmware: rétegek (CAN, PWM, flash elválasztva a hardvertől), a LED-modul vezérlése és védelmei
- 5.3 A vezérlő firmware-je: ESP-Matter, híd a modulok felé, CAN-kezelés
- 5.4 Integráció a Home Assistanttel: párosítás, a meglévő tesztek

*Megjegyzés:* ennek a fejezetnek a mélysége attól függ, mennyi firmware készül el decemberig. Ha a
modul-firmware nem lesz kész, a protokoll terve és a fejlesztőpanelen működő Matter-rész lesz benne.

## 6. Megvalósítás és mérések (~5 oldal)
- 6.1 Beültetés (stencil, reflow)
- 6.2 Élesztés lépésenként (táp → 3,3 V → MCU → CAN)
- 6.3 Mérések: tápfeszültségek, áramkorlát, CAN-kommunikáció, Matter-vezérlés; táblázat, ahol van, grafikon

*Megjegyzés:* a NYÁK-ok november második felében érkeznek, ez a fejezet csak utána írható.

## 7. Összefoglalás és továbbfejlesztés (~2 oldal)
- Mi készült el a célkitűzésből, mi nem
- Továbbfejlesztés: fogyasztásmérés a relémodulon, PoE, CAN-bootloader, 48 V-os változat

## Függelék
- A. Kapcsolási rajzok (mind a négy lap)
- B. Darabjegyzék (összesítve)
- C. A modul-protokoll regisztertáblája

---

## Kérdések

1. Megfelel-e kb. 50 oldal, és jó-e ez az arány: hardver 15, háttér 10, rendszerterv 8, firmware 8, mérés 5?
2. A döntések indoklásából mennyi kerüljön bele? Sok minden változott menet közben (pl. az 5 V-os táp
   helye, az MCU típusa). Érdemes-e ezt „így fejlődött a terv” formában leírni, vagy csak a végleges
   változatot indokoljam?
3. Ha a mérések decemberig csak részben készülnek el, elfogadható-e, hogy a 6. fejezet rövidebb, és
   inkább az élesztést meg az első méréseket írom le?
4. A teljes kapcsolási rajzok mehetnek-e a függelékbe, vagy elég a főszövegben a részletek, és a teljes
   anyag csak a beadott mellékletben legyen?
5. A korábbi ESPHome-os demó bekerüljön-e (pl. a 2. vagy az 5. fejezetbe), vagy hagyjam ki?
