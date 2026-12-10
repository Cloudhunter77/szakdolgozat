# LED-modul – gate-impulzusok kis kitöltésnél (2026-12-08)

LED-modul #1, CH4 (Q205, NCE6080K), 24 V, terhelés: egy 24 V-os ventilátor (szalag nem volt). A parancs a
vezérlőről Matter-attribútumként ment (ep 16, mono:4), a CAN-on át. Szkóp: Siglent SDS1202X-E, 10× szonda, a föld a
modul GND-jén. Holtidő-korrekció: 0 (alapérték). A PWM 25 kHz, 3200 lépés (12,5 ns / lépés).

| Kép | Matter-szint | Várt kitöltés (CIE L*) | Mért |
|---|---|---|---|
| – (nincs kép) | 127 | 18,4 % | a gate-en 18 %, tiszta négyszög; a drainen a ventilátorral 25 % (a ventilátor kondenzátora) |
| `gate-szint30.jpg` (200 ns/div, 5 V/div) | 30 | 1,38 % = 0,55 µs | ≈ 0,57 µs, 12 V; f = 25,0003 kHz; a felfutáson a Miller-plató (~4–5 V) csengéssel |
| `gate-szint10.jpg` (200 ns/div) | 10 | 0,44 % = 0,174 µs | ≈ 165 ns, a csúcs ≈ 9,6 V → a FET bekapcsol |
| `gate-szint1.jpg` (50 ns/div, 0,5 V/div) | 1 | 0,044 % = 1,4 lépés | 1–2 lépéses (≈ 10–25 ns) impulzusok, csúcs ≈ 1,5–3,5 V (a küszöb körül); ~100 MHz-es csengés (a szonda földvezetéke) |
| `drain-szint1.jpg` (500 ns/div, 5 V/div) | 1 | – | a drain ≈ 7 V-ot esik, ~1 µs alatt áll vissza → a FET csak részben nyit |

Következtetés: ~150 ns alatt a gate nem jut biztosan a plató fölé → holtidő (D92, `dead:N`) ≈ 8–10 lépés
(100–125 ns); a végleges érték valódi szalaggal, szemre.

Ugyanezen a napon: szalag nélkül, 24 V-on a drain KI állapotban 21,6 V (a drain-LED + R254 húzza fel); a
fordítva bekötött táp a Q201 (N-FET a GND-ágban, D78) miatt nem okozott kárt; a CAN-lezárás nélkül a busz a
24 V rákapcsolásakor hibás lett (REC 128), lezárással (60 Ω) hibátlan.
