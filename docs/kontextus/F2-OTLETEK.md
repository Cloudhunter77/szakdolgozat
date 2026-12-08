# F2 – a firmware későbbre halasztott ötletei

A **v1, v2 …** a hardver (NYÁK) változatai, az **F1, F2 …** a firmware-é (D130). Az F1 a beadásig (2026-12-11)
bemutatható firmware; ami abból kimarad, ide kerül. A hardver ötletei: `V2-OTLETEK.md`. Új tétel a lista aljára,
forrással.

| Ötlet | Mi kell hozzá | Miért nem most | Forrás |
|---|---|---|---|
| **LSS Fastscan címkiosztás** | a HELLO helyett a vezérlő bitenként keresi meg a cím nélküli modulokat (CiA 305) | a HELLO egyszerűbb, és a modulszámnál elég | D127 |
| **Modulok közötti közvetlen összerendelés** | CANopen PDO-linking: a LED-modul feliratkozik a bemeneti modul eseményére, a vezérlő állítja be → vezérlő nélkül is működik a fali gomb | többletmunka a modulokon; az F1-ben a helyi szabályok a vezérlőn vannak | D132 |
| **Beállítás HA-ból vagy weboldalról** | a modulok beállítása (csatorna-csoportok, áramkorlát, relépárok, bemenettípusok – D128) a vezérlő webes felületén vagy HA-integrációval | az F1-ben elég egy egyszerűbb út | D128 |
| **Színátmenet a Matter szerint** | a vezérlő sűrű köztes értékekkel vezeti a hosszú HS-átmenetet (a színkörön körbe), nem csak a célértéket küldi | a csatornánkénti átmenet a legtöbb esetben elég | D131 |
| **További node-protokollok** | MQTT a Wi-Fi/Ethernetes node-okra; Zigbee firmware-változat | a cél a Matter over Thread | D32 (a `V2-OTLETEK.md`-ből ide tartozik) |
| **Beállítások mentése és visszatöltése** | konzolparancs, ami a címeket (UID → node-ID), a modulok beállítását és a helyi szabályokat egy szövegként kiadja, és az új vezérlőn visszatölti; ugyanitt: egy cseremodul átvehesse a régi modul beállítását | ritka eset, az F1-ben kézzel is újra megadható (`cfg`, `rules`); a Matter-párosítást így is újra kell csinálni | D128, Balázs kérdése (12-04) |
