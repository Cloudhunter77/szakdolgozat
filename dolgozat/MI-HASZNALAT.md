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
| 2026-11-13 | egyeb: projektszervezés | Claude Code | – | Ütemterv és feladatbontás a dolgozathoz és a firmware-hez; a LaTeX-sablon előkészítése | – |
