# Háttér és technológiák – kutatási jegyzetek (#28)

Kérdés–válasz jegyzetek a 2. fejezethez (háttér és technológiák). A válaszok rövidek, forrással. Az
„Érdekesség” sorok nem kötelező anyagok, csak színesítéshez valók. A szöveget Balázs írja (D118), ez csak nyersanyag.

---

## 1. Az okosotthon története – honnan indult?

**Kérdés:** Mik voltak egy ház első „okosnak” mondható funkciói? A termosztát mondható elsőnek? Mikor volt?

**Válasz:** Igen, az automatikus hőmérséklet-szabályozás az első jól dokumentált „okos” házfunkció.
Warren S. Johnson 1883-ban kapott szabadalmat az elektromos szobatermosztátjára (US 281,884), és ebből lett a Johnson
Controls. Albert Butz 1885-ös „damper flapper”-e, egy széntüzelésű kazán huzatszabályozója, a Honeywell kezdete. A
mai értelemben vett otthonautomatizálás az **X10**-zel kezdődött: ezt a skót Pico Electronics fejlesztette ki
1975-ben a táphálózaton küldött vezérlőjelekkel, és 1978 körül került a boltokba. Magát az **„okosház” (smart house)**
kifejezést az amerikai lakásépítők szövetsége (National Association of Home Builders, NAHB) 1984-ben indult
„Smart House” munkacsoportja tette ismertté.

**Idővonal:**

| Év | Mi történt |
|---|---|
| ~1620 | Cornelis Drebbel higanyos termosztátja egy keltetőn (az egyik első visszacsatolt szabályozás) |
| 1883 | Warren S. Johnson elektromos szobatermosztátja (US 281,884) → Johnson Controls |
| 1885–86 | Albert Butz „damper flapper”-e (szabadalom: 1886) → Honeywell |
| 1966 | ECHO IV: Jim Sutherland házi számítógépe, amelyet a család a ház több pontján elhelyezett kezelőkről használt |
| 1975 / 1978 | X10 (Pico Electronics, Glenrothes): kifejlesztés / kereskedelmi forgalom (BSR, Radio Shack, Sears) |
| 1984 | NAHB „Smart House” munkacsoport → a „smart house” kifejezés elterjedése |

**Források:**
- Warren S. Johnson és a szabadalom: [Wikipedia – Warren S. Johnson](https://en.wikipedia.org/wiki/Warren_S._Johnson);
  [Johnson Controls – Our Founder](https://www.johnsoncontrols.com/about-us/history/our-founder);
  [National Inventors Hall of Fame](https://invent.org/inductees/warren-s-johnson)
- Albert Butz / Honeywell: [Wikipedia – Albert Butz](https://en.wikipedia.org/wiki/Albert_Butz);
  [Honeywell – Innovating since 1885](https://www.honeywell.com/us/en/company/history)
- X10: [Wikipedia – X10 (industry standard)](https://en.wikipedia.org/wiki/X10_(industry_standard))
- ECHO IV: [Computer History Museum – The ECHO IV Home Computer: 50 Years Later](https://computerhistory.org/blog/the-echo-iv-home-computer-50-years-later/)
- „Smart house” 1984: [Pro Builder – Being Smart About Smart Homes](https://www.probuilder.com/products/home-technology/blog/55200663/being-smart-about-smart-homes)
- Drebbel: [Wikipedia – Cornelis Drebbel](https://en.wikipedia.org/wiki/Cornelis_Drebbel);
  [Encyclopedia.com – Development of the Self-Regulating Oven](https://encyclopedia.com/science/encyclopedias-almanacs-transcripts-and-maps/development-self-regulating-oven);
  a szakirodalmi alapmű: Otto Mayr, *The Origins of Feedback Control*, MIT Press, 1970

**Érdekesség:**
- Johnsonnak egy gyakorlati gond adta az ötletet: az egyetemen egy gondnok óránként végigjárta a tantermeket, és
  kézzel nyitotta-zárta a fűtés csappantyúit.
- Az „X10” nem rövidítés: ez volt a Pico Electronics tizedik projektje.
- Az ECHO IV 1966-tól 1976-ig működött Sutherlandék házában (a CHM szerint 1966. április 16-án indult el). Négy nagy
  szekrényt foglalt el, és a Westinghouse egy ipari folyamatirányító gépének (PRODAC IV) leselejtezett moduljaiból
  épült. A múzeum szerint „maga a ház is a számítógép része volt”.
- Drebbel termosztátja fordítva működött, mint a mai: melegedéskor nem a hőforrást vette le, hanem hideg levegőt
  engedett be.

**Óvatosan:** az, hogy Johnsoné volt „a világ első szobatermosztátja”, főleg a Johnson Controls saját anyagaiból
származik. A Wikipedia szerint nem ez volt az első bimetálos termosztát. A dolgozatba érdemesebb így írni:
„az egyik első szabadalmaztatott elektromos szobatermosztát”.

---

## 2. A termosztáttól a Matterig – folytatás a 2. fejezethez (2026-11-22)

Új tények a fejezetvázlathoz (a vázlat a chatben, Balázs írja át):

| Év | Mi történt | Forrás |
|---|---|---|
| 1935 | Minneapolis-Honeywell Chronotherm (T105): órás termosztát, napszak szerint állít; „Heat Acceleration”, vagyis előre bekapcsolja a kazánt; ára 41 $ | [Smithsonian NMAH](https://si.edu/object/minneapolis-honeywell-chronotherm-thermostat-1935%3Anmah_1392973) |
| 1999 / 2002 | KNX: az EIB, a BatiBUS és az EHS egyesülése (Konnex Association, 1999. május); a KNX-specifikáció 2002-ben jelent meg (EIB-alapú); szabvány: EN 50090, ISO/IEC 14543 | [KNX – #KNXis35](https://knx.org/news/knxis35-knx-history-and-evolution); [Wikipedia – KNX](https://en.wikipedia.org/wiki/KNX_(standard)) |
| 1999–2001 | Z-Wave (dán Zensys); a források 1999 és 2001 között ingadoznak; 2018 óta a Silicon Labsé | [Wikipedia – Z-Wave](https://en.wikipedia.org/wiki/Z-Wave) |
| 2004 | A Zigbee-specifikáció jóváhagyása (2004. dec. 14.), nyilvános: 2005. jún. 13.; IEEE 802.15.4-re (2003) épül | [phys.org (2004)](https://phys.org/news/2004-12-zigbee-specification-ratified.html); [Wikipedia – Zigbee](https://en.wikipedia.org/wiki/Zigbee) |
| 2011 | Nest Learning Thermostat (2011. okt. 25., Tony Fadell): Wi-Fi, kb. egy hét alatt megtanulja a háztartás szokásait; ára 249 $ | [Engadget (2011)](https://www.engadget.com/2011/10/25/ipod-fathers-unveil-their-next-project-the-nest-learning-thermo); [Wikipedia – Google Nest](https://en.wikipedia.org/wiki/Nest_Labs) |
| 2019 | Project CHIP (Connected Home over IP): Amazon, Apple, Google, Zigbee Alliance (→ CSA) | [Wikipedia – Matter](https://en.wikipedia.org/wiki/Matter_(standard)) |
| 2022 | A Matter 1.0 megjelenése (2022. okt. 4.) | [CSA – Matter Arrives](https://csa-iot.org/newsroom/matter-arrives/) |

**Érdekesség:**
- A Chronotherm külsejét Henry Dreyfuss tervezte, aki később a híres kerek Honeywell-termosztátot (T86/T87,
  „The Round”) is ([Cooper Hewitt](https://collection.cooperhewitt.org/objects/18654519),
  [MoMA](https://www.moma.org/collection/works/292753)).
- Tony Fadell, a Nest alapítója, előtte az iPod fejlesztését vezette az Apple-nél; a Nest ötlete a saját
  Lake Tahoe-i házának építésekor jött, mert nem tetszettek neki a kapható termosztátok
  ([Fortune, 2011](https://dc.fortune.com/2011/10/25/father-of-the-ipod-shows-off-his-new-project/)).
- A Mattert eredetileg 2020-ra ígérték, aztán 2021-re, végül 2022 őszén jelent meg.

**Nyitott:** a ScienceDirect-cikk (`pii/S2542660523002676`, az *Internet of Things* folyóirat, Elsevier) szerzőjét
és címét a keresés nem találta meg. A bibliográfiához a cikk oldaláról kell kimásolni (DOI, szerzők, cím, év).

---

## 3. Matter – ötletlista a bővebb tárgyaláshoz (2026-11-22)

Csak irányok; a szöveg Balázsé.

1. **Miért jött létre:** a széttöredezettség (saját app és híd minden gyártónál; HomeKit / Alexa / Google Home
   egymással nem működött együtt) → Project CHIP 2019 dec. → Matter 1.0 2022. okt. 4. (kétszer halasztva).
   Érdekesség: a Zigbee-t gondozó szervezet (Zigbee Alliance → CSA) viszi a Mattert is.
2. **Technika:** alkalmazási rétegbeli szabvány IP fölött; az átviteli közeg Wi-Fi, Thread vagy Ethernet. **A BLE
   csak a párosításhoz kell, nem üzemi közeg.** Helyi vezérlés, felhő nélkül; nyílt forrású SDK (connectedhomeip).
3. **Adatmodell:** Node → Endpoint → Cluster → Attribute / Command / Event; eszköztípus = clusterek összessége
   (pl. Extended Color Light: On/Off + Level Control + Color Control). **Bridge / Aggregator** → a projekt CAN-moduljai
   bridged endpointok (D21).
4. **Párosítás, biztonság:** QR-kód / 11 jegyű kód; PASE (párosítás) → CASE (üzem); DAC-tanúsítvány, DCL
   (Distributed Compliance Ledger) – saját példa: teszt VID 0xFFF1, „test-net DCL” a HA-ban; multi-admin.
5. **Verziók:** 1.1 (2023. máj., alvó eszközök / ICD) · 1.2 (2023. okt., háztartási gépek, füstérzékelő) ·
   1.3 (2024. máj., energiamérés, elektromosautó-töltő) · 1.4 (2024. nov., napelem, akku, hőszivattyú, jobb multi-admin) ·
   1.5 (2025. nov., kamera, árnyékolók, dinamikus energiaár). A projekt esp_matter 1.5-öt használ.
6. **Kritika:** lassú elterjedés, kevés eszköztípus az elején, drága tanúsítás, a vezérlők eltérő támogatása
   (saját példa: a színmód csak részben működik; matterjs-server #1016 – futás közben hozzáadott endpoint).
7. **Összevetés:** Matter / Zigbee / Z-Wave / KNX / gyártói Wi-Fi (Tuya) / ESPHome – IP-alapú-e, helyi-e,
   gyártófüggetlen-e, vezetékes vagy vezeték nélküli, nyílt-e. A részletes választási indoklás a 3. fejezetbe kerüljön.

**Források:** [CSA – specifikáció letöltése](https://csa-iot.org/developer-resource/specifications-download-request/) ·
[Matter Handbook](https://handbook.buildwithmatter.com/specification/) ·
[CSA – Matter 1.0](https://csa-iot.org/newsroom/matter-arrives/) ·
[CSA – Matter 1.5](https://csa-iot.org/newsroom/matter-1-5-introduces-cameras-closures-and-enhanced-energy-management-capabilities/) ·
[Matter Alpha – verziótörténet](https://matteralpha.com/explainer/matter-version-history-every-update-feature-explained)
(másodlagos; a dátumokat a CSA-oldalakon ellenőrizni) · Espressif esp-matter dokumentáció

---

## 4. Thread – javasolt sorrend (2026-11-22)

1. **Kapcsolódás a Matterhez:** a Matter mondja meg, *mit* küldenek egymásnak az eszközök, a Thread azt, *hogyan* jut el.
2. **Eredet:** Thread Group 2014. júl. 15. (Nest, Samsung, ARM, Silicon Labs, Freescale, Yale, Big Ass Fans); a Thread
   előtte már a Nest termékeiben futott; OpenThread 2016 (BSD-licenc). A Thread 1.3 tette lehetővé a Mattert.
3. **Rétegek:** IEEE 802.15.4 (ugyanaz, mint a Zigbee alatt) → 6LoWPAN (tömörített IPv6) → minden eszköznek saját IPv6-címe van.
4. **Mesh, szerepek:** Router, End Device, Sleepy End Device; a Leadert a hálózat választja, nincs egyetlen kritikus központ.
5. **Border router:** a Thread-hálózat és a házi Wi-Fi / Ethernet összekötése (saját példa: a HA melletti border router).
6. **ESP32-C6:** van 802.15.4-es rádiója; Thread és Zigbee egyszerre nem, Wi-Fi + Thread csak időosztással.

**Források:** [ARM – Introducing Thread (2014)](https://www.arm.com/company/news/2014/07/introducing-thread-a-new-wireless-networking-protocol-for-the-home) ·
[Thread Group – 10 év](https://threadgroup.org/newsroom/blog/milestones-meaning-10-years-of-smart-home-and-building-tech-innovation) ·
[9to5Google – OpenThread (2016)](https://9to5google.com/2016/05/11/nest-opensource-openthread-networking-protocol/) ·
[Silicon Labs – Thread Fundamentals](https://docs.silabs.com/openthread/2.7.0/thread-fundamentals/01-overview) ·
openthread.io · RFC 4944, RFC 6282 (6LoWPAN)

---

## 5. IEEE 802.15.4 – kibontás (2026-11-22)

1. **Mi ez:** IEEE-szabvány alacsony adatsebességű, kis fogyasztású vezeték nélküli hálózatokhoz (LR-WPAN), az első változat
   2003-as. **Csak a PHY és a MAC réteget írja le**, ezért épülhet rá a Zigbee és a Thread is, egymással nem kompatibilisen.
2. **PHY:** 2,4 GHz, 16 csatorna (11–26), 5 MHz-es csatornatávolság, O-QPSK + DSSS, 250 kbit/s (alkalmazási szinten ~50 kbit/s);
   sub-GHz: 868 MHz (EU), 915 MHz (USA), 20–40 kbit/s. A Thread csak a 2,4 GHz-et használja.
3. **Kis keret:** legfeljebb 127 bájt; egy IPv6-fejléc magában 40 bájt → ezért kell a 6LoWPAN-tömörítés (híd a Threadhez).
4. **MAC:** CSMA-CA; FFD (koordinátor / router lehet) és RFD (csak végpont) → Thread: router / end device; 64 bites és 16 bites cím,
   PAN ID; AES-128 a MAC-szinten.
5. **Együttélés a Wi-Fi-vel:** a 25-ös és 26-os csatorna esik legtávolabb a Wi-Fi 1/6/11-től; a 26-os egyes régiókban csak
   csökkentett teljesítménnyel, és nem minden eszköz támogatja. A C6-ban a Wi-Fi és a 802.15.4 egy rádión osztozik.
6. **Ábraötlet:** alul közös 802.15.4, felette két oszlop – Zigbee-verem vs. Thread-verem (6LoWPAN → IPv6 → UDP → Matter).

**Érdekesség:** a 802.15.4z kiegészítés ultraszéles sávú (UWB) helymeghatározás – ezt használja az Apple U1 chipje az iPhone-ban
és az AirTagben. Ugyanaz a szabványcsalád fut a Zigbee-s villanykapcsolóban és az AirTagben.

**Források:** [Wikipedia – IEEE 802.15.4](https://en.wikipedia.org/wiki/IEEE_802.15.4) ·
[R. Jain – Low Rate WPAN (WUSTL)](https://classes.engineering.wustl.edu/~jain/cse574-16/ftp/j_12wpn.pdf) ·
[An Introduction to IEEE STD 802.15.4](https://www.inf.ufes.br/~zegonc/material/Redes%20de%20Sensores%20sem%20Fio/IEEE_802.15.4-ARTIGO-An%20Introduction%20to%20IEEE%20STD%20802.15.4.pdf) ·
[Silicon Labs – Zigbee coexistence](https://docs.silabs.com/zigbee/9.1.1/zigbee-coexistence-overview) ·
[Coppens et al. – UWB Standards (arXiv)](https://arxiv.org/pdf/2202.02190) ·
[iFixit – Apple U1](https://www.ifixit.com/News/33257/inside-the-tech-in-apples-ultra-wideband-u1-chip) ·
elsődleges: IEEE Std 802.15.4-2020 (IEEE GET programon ingyenes)

---

## Nyitott pontok a `02-hatter.tex`-ben (2026-11-22)
- A 17. és a 19. sorban újra „elektronikus hőelem” és „elektronikus termosztátok” áll (a javítást a szerkesztő felülírta):
  → „elektronikus (pl. NTC-termisztoros) vagy mechanikus (bimetálos) érzékelővel”, ill. „elektromos termosztátok”.
- „▎” karakterek a KNX/Z-Wave bekezdésben („nem▎”, „saját▎”) – törölni.
- Z-Wave: nem az első vezeték nélküli rendszer (az X10-nek is volt rádiós távirányítója); 1999 a fejlesztés éve.
- Matter-bekezdés: a BLE nem üzemi közeg (csak párosítás); az Ethernet kimaradt.
- Elírások: „erre seszolgáló”, „szávsélességű”, „hőmérsékelt”, „az 19. század”, „okostelfon”, „azoakt”.
- Linkek helyett `\cite{}` + bib; a ScienceDirect-cikk (`pii/S2542660523002676`) szerzője és címe még hiányzik.
