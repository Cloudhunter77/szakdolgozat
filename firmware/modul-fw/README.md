# Modul-firmware (STM32L433 modulmag)

A modulok firmware-e. Most a **hardverfüggetlen rész** készül (`core/`), Linuxon tesztelve; a CubeMX-es STM32-rész
(CAN, időzítők + DMA, ADC, COMP/DAC, UID, HW-ID) a #35-ben jön mellé, és csak a `core/` függvényeit hívja.
A protokoll: [`../modul-protokoll`](../modul-protokoll), a specifikáció: `docs/kontextus/MODUL-PROTOKOLL.md`.

| Fájl | Mi |
|---|---|
| `core/led_engine.h/.c` | LED-motor: átmenet az érzeti skálán, CIE L* görbe, áramkorlát (előrecsatolás a CH_MAX-okból + a blokkbiztosíték RMS-árama ≤ 75 % + visszacsatolás a mért áramból, a szín nem változik), szigma-delta dithering a holtidő-kalibrációval, hardveres lekapcsolás, drain-diagnosztika, önteszt (D92, D99, D125, D129) |
| `core/led_app.h/.c` | LED-modul alkalmazás: mp_node + regisztertábla + RPDO1/TPDO1/TPDO2/EMCY a motorhoz kötve; a hardver callbackek mögött |
| `core/relay_engine.h/.c`, `core/relay_app.h/.c` | relémodul: reteszelt párok holtidővel, leghosszabb BE-idő, impulzus, tekercsfeszültség-figyelés (JAVASLAT) |
| `core/input_engine.h/.c`, `core/input_app.h/.c` | bemeneti modul: pergésmentesítés bemenetenként, élek időbélyeggel és sorszámmal, analóg küszöb, HDC3020 (JAVASLAT) |
| `test/test_led_engine.c` | a motor egységtesztjei + kis fényerős mérőszámok |
| `test/test_led_app.c` | integrációs teszt: vezérlő (mp_master) + 2 virtuális LED-modul szimulált buszon |
| `test/test_relay.c`, `test/test_input.c` | a relé- és a bemeneti modul tesztjei (motor + a vezérlővel) |

```bash
cd firmware/modul-fw
make test
```

## Hogyan kapcsolódik majd a hardverhez (#35)
- `led_app_tick()` 1 ms-onként (SysTick vagy főciklus); `led_app_rx()` a CAN RX FIFO-ból.
- `led_fill()` a PWM-időzítők DMA-pufferéhez: periódusonként 6 CCR (TIM1 CH1–3, TIM15 CH1–2, TIM16 CH1 – D79);
  pl. 25 periódus (1 ms) félpufferenként. A fázistolás (D99) az időzítők beállítása, nem a motoré.
- `led_app_on_break()` a TIM-break megszakításból (COMP2 → BKIN); `hw.rearm` a MOE visszakapcsolása.
- `led_app_set_meas()` / `led_app_set_drains()` az ADC-ből (pl. 100 Hz / 10 Hz).
- Önteszt: ha `led_selftest_pending()` ≠ 0, az első felfutás alatt időzítő-triggerelt ADC a csatorna impulzusának
  közepén → `led_selftest_result()`.

## Kis fényerő (D92) – a teszt mérőszámai (80 MHz, 25 kHz → 3200 lépés, 120 lépés holtidő)
- mind a 65 535 érzeti kód különböző kimenetet ad; 1 % fényerő felett a legnagyobb lépcső 0,025 %;
- a legkisebb fényerő 0,00013 % (átlagosan 0,004 PWM-lépés, szigma-deltával);
- a dither-minta csak az 1–9. kódon (0,0017 % alatt) esik 1,25 kHz alá (IEEE 1789: felette nincs villogás-kockázat).

## Hardveren kimérendő
- a holtidő (LED_CH_DEADTIME) a tényleges kábellel és szalaggal;
- a drain-küszöbök (`LED_DRAIN_ZERO_MV`), és hogy a „nincs szalag” a KI-állapotú drain-feszültségből (D65)
  felismerhető-e – a drain-LED és a szalag együtt húzza a draint; a motor ezért a „nincs szalag”-ot az öntesztből
  veszi (D125);
- az önteszt csúcsáram-mérése (az INA181 sávszélessége vs. a rövid impulzus).
