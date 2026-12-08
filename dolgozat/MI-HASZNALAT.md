# Generatív MI használata – napló a nyilatkozathoz (D116)

A BME VIK sablonjában kötelező „Nyilatkozat generatív mesterséges intelligencia alkalmazásáról”
(`include/AI_nyilatkozat_tablazat_HU.tex`). A táblázat felhasználási módonként kéri: az eszköz nevét, az
érintett részeket (fejezet, oldal), a használat becsült arányát és a prompt lényegét. Ez a napló
azért készül, hogy a beadáskor pontosan és őszintén kitölthető legyen.

**Szabály:** minden munkamenet, amely MI-vel a dolgozatba vagy a projektbe (kód, hardver, szöveg) érdemben
dolgozik, egy sort ír ide. A kategóriák a nyilatkozat soraival egyeznek.

Kategóriák: `irodalom` (irodalomkutatás) · `kod` (programkód generálása) · `otlet` (új ötletek, megoldási
javaslatok) · `vazlat` (szövegstruktúra, vázlatpontok) · `szoveg` (szövegblokkok létrehozása) · `kep`
(illusztráció) · `adatviz` (grafikonok adatpontokból) · `prezentacio` · `egyeb` (nevezd meg).

## Eddigi használat (2026-11-13 előtt) – összefoglaló, Balázs ellenőrizze és pontosítsa

| Kategória | Eszköz | Érintett rész | Mire (a prompt lényege) |
|---|---|---|---|
| otlet | Claude (claude.ai) | rendszerterv, hardver | Architektúra- és alkatrészválasztási javaslatok, döntés-előkészítés (`docs/kontextus/beszelgetesek/`, `DONTESEK.md`) |
| irodalom | Claude (claude.ai, Claude Code) | háttér, hardver | Adatlapok, szabványok (Matter, Thread, CAN) áttekintése, összevetése |
| kod | Claude Code | `firmware/esphome-demo`, `firmware/matter-c6` | ESPHome-konfig és ESP-Matter firmware (CCT-szalag, állapotjelző LED) |
| kod | Claude Code | `hardware/gen/` | KiCad-segédszkriptek (ellenőrzés, BOM, beszerzés, gyártási kimenet) |
| egyeb: tervezéstámogatás | Claude Code | kapcsolási rajzok | A rajzok első változata szkripttel generálva, később kézzel szerkesztve (D67); a NYÁK-huzalozás kézi |
| egyeb: dokumentáció | Claude Code | `docs/kontextus/` | Specifikációk, döntésnapló, munkanapló vezetése |

## Napló (2026-11-13-tól, legújabb felül)

| Dátum | Kategória | Eszköz | Érintett rész | A prompt lényege | Arány (becslés) |
|---|---|---|---|---|---|
| 2026-12-06 | kod | Claude Code | firmware: vezérlő (`firmware/vezerlo-c6/`) | Balázs kérésére: a CAN tesztje a jumperek után (önteszt), a HA-figyelő prioritása, a vezérlő RGB LED-je Matter-lámpaként (HA-ból vezérelhető) | kód: ~100 % MI |
| 2026-12-04 | kod | Claude Code | firmware: a LED-modul blokkbiztosíték-korlátja (`firmware/modul-fw/core/led_engine.c`) | A korlát átlagáram helyett RMS-árammal számol, tesztekkel; a hibát Claude találta kódolvasáskor, a javításról Balázs döntött | kód: ~100 % MI |
| 2026-11-30 | szoveg, egyeb: ábra | Claude Code | 3. fejezet (Rendszerterv) – rövidítés, egységes absztrakciós szint | A konzulens visszajelzése és a terjedelmi keret (D139, D140) alapján a 3.1 leveleinek átírása rendszerszintűre (18 → 10 oldal), a kikerült részletek átadása a 4–6. fejezetnek (`docs/dolgozat-3-bol-kikerult.md`), az ág-ábrák a függelékbe, a követelményfa-ábrák dobozfeliratainak átírása és tömörebb elrendezés | szöveg: ~90 % MI, a tartalom és a döntések Balázséi; ábra: 100 % MI |
| 2026-11-26–29 | szoveg, egyeb: ábra | Claude Code | 3. fejezet (Rendszerterv) – 3.2 Architektúra, 3.3 A modulbusz, 3.4 Tervezési döntések | A három szakasz szövege Claude-tól a projekt döntései alapján, Balázs javításaival (a követelménykódok kihagyása, a PWM-érv pontosítása, egyszerűbb ábrák); két rendszerábra szkripttel (`figures/rendszer.py`, draw.io), a buszok összehasonlító táblázata, a HW-ID sávtáblázata és az osztó rajza (circuitikz) | ábra, táblázat: 100 % MI; szöveg: ~90 % MI, a tartalom és a döntések Balázséi |
| 2026-11-30 | kod | Claude Code | firmware: a vezérlő HA-tesztje, 8 MB-os flash-kiosztás; a LED-modul STM32-es hardverrétege (`firmware/vezerlo-c6/`, `firmware/modul-stm32/`) | Balázs kérésére: a HA-párosítás hibakeresése és a talált hibák javítása (RGB-árnyalat, visszajelző villanás), a flash-kiosztás átállítása (D137); a LED-modul firmware-ének hardverrétege az STM32L433-ra (CAN, PWM DMA-val, túláram-védelem, mérések) a KiCad-rajz alapján | kód: ~100 % MI; a tesztelés (telefon, HA) és a döntések Balázséi |
| 2026-11-30 | egyeb: ábra | Claude Code | 5. fejezet (Firmware) – ábrák (`dolgozat/figures/firmware.py` → `firmware.drawio`, 9 lap) | Balázs kérésére ábrák a firmware működéséről: rétegek (vezérlő + modul, közös hardverfüggetlen kód), egy modul csatlakozásának szekvenciája (címkiosztás → beállítás → működés), a LED-modul jelútja (PWM, túláram-védelem, mérések), a hat PWM-kimenet fázistolása, a vezérlő feladatai és sorai, a modul állapotai, a Matter-endpointmodell, a fénymotor lépései az érzeti görbével, a vezérlő flash-kiosztása; a tartalom a saját firmware-ből és a protokoll-specifikációból | ábrák: ~100 % MI, Balázs átnézi |
| 2026-11-29 | kod | Claude Code | firmware: a vezérlő Matter-hídja (`firmware/vezerlo-c6/`), virtuális LED-modul | Balázs kérésére a vezérlő F1-es firmware-e: Matter-over-Thread híd (Aggregator, bridged endpointok a modulok beállításából – D135), a modulbusz feladata, helyi szabályok HA-kiesésnél (D132), állapot-visszaállítás (D22), konzol, a LED-modul logikája virtuális modulként a C6-on; hardveren tesztelve, a talált hibák javítva (busy loop, TWAI-meghajtó versenyhelyzete, endpoint-visszaállítás) | kód: ~100 % MI; a modell és a döntések Balázséi |
| 2026-11-29 | kod | Claude Code | firmware: vezérlő hardverréteg és élesztő firmware (`firmware/vezerlo-hw/`, `firmware/vezerlo-teszt/`) | Balázs kérésére élesztő firmware az első beültetett vezérlőhöz: önteszt (táp, V_BUS, flash, W5500, CAN self-test), konzolparancsok, W5500-hibakeresés a mérései alapján | a kód ~100 % Claude; a hardveres mérések és a döntések Balázséi |
| 2026-11-26 | kod, otlet | Claude Code | firmware: modul-protokoll, modul-firmware (LED, relé, bemenet), vezérlő-mag (`firmware/modul-protokoll/`, `firmware/modul-fw/core/`, `firmware/vezerlo-core/`), `docs/kontextus/MODUL-PROTOKOLL.md` | A CAN-modulprotokoll tervezése kérdés-körökben (Balázs döntött: D127–D133 – bitráta, CANopen-minta, hello-címkiosztás, a vezérlő–modul határ, LED-keretek), majd a hardverfüggetlen C-kód és Linux-tesztek generálása: protokoll-könyvtár, LED-motor (érzeti görbe, átmenet, szigma-delta, áramkorlát, diagnosztika), relé- és bemeneti modul (javaslat), a vezérlő színkeverése, beállítás-szövege, gesztusai és helyi szabályai | kód: ~100 % MI; a döntések Balázséi, a relé/bemenet részletei még jóváhagyásra várnak |
| 2026-11-23–25 | szoveg, egyeb: ábra | Claude Code | 3. fejezet (Rendszerterv) – 3.1 Követelmények (bevezető + A–G ág) | A követelményfa F, G, A, B, I ágának rendezése kérdés–válasz körökben (D120–D123), átbetűzés A–G-re; az ábra generáló szkripttel (`figures/kovetelmenyfa.py`, 8 lap, draw.io-export); Balázs vázlatából az A ág átfogalmazása, a B–G ág szövege Claude-tól Balázs pontos utasításai és javításai alapján (mi maradjon ki, mi kerüljön bele, megfogalmazás); FET-veszteség képlete forrással | ábra: 100 % MI; szöveg: ~80 % MI, tartalom és döntések Balázsé |
| 2026-11-22 | vazlat, egyeb: ábra | Claude Code | 3. fejezet (Rendszerterv) – követelményfa | A fa C és E ágának átrendezése kérdés–válasz körökben (Claude javaslatai, Balázs döntései – D119), a `docs/kovetelmeny-fa.md` és a `kovetelmenyfa.drawio` ábra frissítése | szerkezet: Balázs döntése MI-javaslatok alapján; ábra (XML): 100 % MI |
| 2026-11-22 | irodalom, vazlat | Claude Code | 2. fejezet (Háttér) – az okosotthon története | Forrásgyűjtés az okosotthon történetéhez (termosztát 1620/1883, X10, KNX, Zigbee, Nest, Matter), ötletlisták a Matter, a Thread és az IEEE 802.15.4 tárgyalásához (`docs/kutatas/hatter-jegyzetek.md`), egy mondat fordítása, Balázs kérésére vázlatbekezdések a fejezet folytatásához (a chatben, Balázs átírta), két szakmai javítás a `02-hatter.tex`-ben | jegyzet: 100 % MI; vázlat: ~100 % MI, a végleges szöveg Balázsé |
| 2026-11-22 | egyeb: anyaggyűjtés | Claude Code | 1. fejezet (Motiváció / követelmények) | Balázs által korábban megfogalmazott követelmények összegyűjtése a döntésnaplóból és a chat-jegyzetekből, forrásmegjelöléssel (`docs/kovetelmenyek-gyujtes.md`); a szöveget Balázs írja | lista: 100 % MI, szöveg: 0 % |
| 2026-11-15 | szoveg | Claude Code | 1. fejezet (Bevezetés), első mondat | Balázs kérésére egy nyitómondat a bevezetésbe (a LaTeX-szintaxis kipróbálásához is); Balázs a saját szövegére cserélte, nem maradt a dolgozatban | 0 % (törölve) |
| 2026-11-15 | vazlat | Claude Code | teljes dolgozat (fejezetlista) | Fejezetlista oldalbecsléssel és kérdésekkel a konzulensnek, a projekt specifikációiból és döntésnaplójából (`docs/konzultacio/2026-11-15-fejezetlista.md`); Balázs átnézi | vázlat: ~90 % MI |
| 2026-11-13 | egyeb: projektszervezés | Claude Code | – | Ütemterv és feladatbontás a dolgozathoz és a firmware-hez; a LaTeX-sablon előkészítése | – |
