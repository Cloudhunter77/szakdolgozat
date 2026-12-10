# LED-modul: a PWM-időzítők fázistolása (D99) – szkópmérés (2026-12-10 éjjel, #36)

Összeállítás: LED-modul 24 V-on, szalaggal (RGB a CH1–3-on, CCT a CH5–6-on); a modul beállítása
`rgb:1-3 cct:5-6@2700/6500 limit:15000 trip:18000 dead:8`. Az RGB-lámpa piros (hue 0, telítettség 254), a CCT-lámpa
középső színhőmérsékleten, mindkettő 127-es Matter-szinten. Rigol DS1054Z, 5 V/osztás, 10 µs/osztás, trigger az 1.
csatorna felfutó élén.

- 1. csatorna (sárga): a **CH1** FET-jének (Q202) gate-je – TIM1, PWM1 (az impulzus a periódus elején).
- 2. csatorna (kék): a **CH6** FET-jének (Q207) gate-je – TIM16, PWM1.
- A szondák földje a FET-ek source-án.

![CH1 és CH6 gate-jele](ch1-ch6-fazistolas.jpg)

| | Várt | Mért (a képről) |
|---|---|---|
| Frekvencia | 25 kHz | 25,0005 kHz |
| Kitöltés a 127-es szinten (CIE L*) | 18,4 % (7,4 µs) | ≈ 7,5 µs mindkét csatornán |
| Gate-feszültség | 12 V (a meghajtó tápja) | Top 12,3 V |
| A CH6 felfutó éle a CH1-é után | 2/3 periódus = 26,7 µs | ≈ 27 µs (≈ 13 µs-mal a CH1 következő éle előtt) |

## Egy blokkon belül: CH1 (PWM1) és CH2 (PWM2)

Ugyanez a bekötés, a 2. szonda a **CH2** FET-jének (Q203) gate-jén; az RGB-lámpa fehér, 127-es szinten.

![CH1 és CH2 gate-jele](ch1-ch2-blokkon-belul.jpg)

- Mindkét impulzus ≈ 7,2–7,5 µs, 25 kHz, 12,3 V.
- A **CH1** impulzusa a periódus **elején**, a **CH2**-é a **végén** van: a CH2 lefutó éle épp ott van, ahol a CH1
  következő impulzusa kezdődik (a kurzor a határon, 87,4 µs). A blokk két csatornája így egymás után kapcsol, 50 %
  alatti kitöltésnél átlapolódás nélkül – a közös blokkbiztosítékon kisebb a csúcsáram (D99, D146).

## Következtetés

A három időzítő (TIM1: CH1–3, TIM15: CH4–5, TIM16: CH6) nem egyszerre kezdi a periódust. A TIM16 a TIM1 után 2/3
periódussal indul (a TIM15 1/3-dal), ahogy a firmware a `led_hw_start`-ban beállítja. Így a csatornák impulzusai
eltolva kapcsolnak, és a puffer-kondenzátor (C203) ripple-árama kisebb. **A D99 fázistolása hardveren igazolva.**

Mellékesen: az 1. csatornán látszó kis tüskék a többi csatorna éleinek áthallásai; a szonda földvezetéke miatt.
