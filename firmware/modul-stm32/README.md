# Modulmag (STM32L433RCT3) – a modulok firmware-e a hardveren (#35, #10)

A modulok logikája a hardverfüggetlen magban van ([`../modul-fw/core`](../modul-fw/core), Linuxon tesztelve) és a
protokollban ([`../modul-protokoll`](../modul-protokoll)). Ez a mappa a **vékony hardverréteg** az L433-ra, és
belőle a három modul firmware-e: **LED** (`led/`), **relé** (`relay/`) és **bemeneti** (`input/`, #38) – mind a
közös `board/` rétegre épül.

```bash
bash ms.sh build             # build/led_modul.bin, rele_modul.bin, bemeneti_modul.bin
bash ms.sh probe             # látja-e az ST-Link az MCU-t
bash ms.sh flash led         # feltöltés SWD-n (J1); a modul neve kötelező: led | rele | bemeneti
bash ms.sh uart              # debug-kimenet (J1 UART, 115200) – USB-UART átalakító kell
```

A `flash` előbb a chip-azonosítót nézi (0x435 = STM32L43x): a Nucleo ST-Linkje a CN2 jumpereivel a saját MCU-ját
látná (2026-12-08: ott F103, chipid 0x410). **Üres chip első írása után a modult egyszer áramtalanítani kell:** az L4 a
„flash üres” jelzőt (PEMPTY) csak bekapcsoláskor értékeli újra, addig a reset a ROM-bootloadert indítja (a relémodulon
így történt; a `flash` ilyenkor szól). Rossz modulra töltött firmware nem kapcsol semmit: a HW-ID nem
egyezik, a kimenetek KI maradnak, a LED hibát villog.

Kell hozzá (egyszer, Balázs futtatja): `sudo apt install gcc-arm-none-eabi libnewlib-arm-none-eabi stlink-tools`,
és az STM32Cube L4 csomag (`~/STM32Cube/Repository/STM32Cube_FW_L4_V1.18.2` – a CubeMX már letöltötte). A HAL, a
CMSIS, az indítókód és a linker-szkript onnan jön; a repóban csak a saját kód és a `inc/stm32l4xx_hal_conf.h` van.

## Felépítés

| Fájl | |
|---|---|
| `board/board.c` | órajel (HSE 8 MHz → 80 MHz; ha a kvarc nem indul: HSI16, a UART-on jelzi), UID, HW-ID / HW_REV (16 sáv), állapot-LED, IWDG, `printf` → USART3 |
| `board/can_hw.c` | bxCAN 500 kbit/s (PA11/PA12, 16 tq, 87,5 %), minden ID átmegy, RX-megszakítás → körpuffer, saját TX-sor, ABOM |
| `led/led_hw.c` | PWM + DMA, túláram-védelem (DAC → COMP2 → break), ADC-mérések, DRV_EN, önteszt |
| `led/main.c` | összekötés: CAN ↔ `led_app`, 1 ms-os ütem, a kimenetek engedélyezése |
| `board/adc_hw.c` | egyszerű folyamatos ADC (DMA, megszakítás nélkül, 8 kör átlaga) a relé- és a bemeneti modulnak; VDDA a VREFINT-ből, MCU-hő |
| `relay/main.c` | relémodul: REL1–4 = PB12–15 → ULN2803A (aktív magas, egy BSRR-írással), VIN_SENSE (PB1, × 16) → tekercsfeszültség-figyelés, VBUS (PC1), CT_SENSE (PA0 – v2, D37: csak kiírja). HW-ID 2 = 24 V-os, 4 = 12 V-os tekercs; más HW-ID-vel a relék KI maradnak |
| `input/main.c` | bemeneti modul: IN0–IN6 = PA0–PA6; a láb a bemenet módját követi (digitális: bemenet, 1 ms-onként olvasva; analóg / KI: analóg mód, ADC1_IN5–11, 20 Hz, a lábon mért mV – osztóval a jel ennek többszöröse); HDC_ALERT (PC2) sima bemenet |
| `input/hdc3020.c` | HDC3020 az I²C1-en (PB8/PB9, 100 kHz, cím 0x44): 2 s-onként egyszeri mérés, CRC-8 ellenőrzés, hiba után az I²C újraindul |

## A LED-modul hardverének kezelése

| Mi | Hogyan |
|---|---|
| PWM | 25 kHz, 3200 lépés. CH1–3 = TIM1 CH1–3 (PA8–10), CH4–5 = TIM15 CH1–2 (PB14/15), CH6 = TIM16 CH1 (PB8). A CCR-eket időzítőnként körkörös DMA tölti (update-burst: DMA1 Ch6/Ch5/Ch3), 1 ms-os félpufferenként a motor `led_fill()`-je |
| D99 – ripple | a három időzítő 1/3 periódussal eltolva; a CH2 és a CH5 a periódus **végén** kapcsol (PWM mód 2), a többi az elején |
| Túláram (D53) | I_SENSE (PA3) → COMP2+, DAC1_OUT1 (PA4) → COMP2−, COMP2 → TIM1/15/16 break: a hardver azonnal lekapcsol (MOE = 0, a kimenetek alacsonyak). Küszöb: `trip_ma / 20` mV (1 mΩ × 50 = 50 mV/A), alapból 18 A |
| Visszakapcsolás (D129) | csak új RPDO1-parancsra (`led_app` → `rearm`) |
| Mérések | ADC1 körkörös DMA, 16 tag: I_SENSE 4×, VBUS, V_RAIL, VIN, T_SENSE, DS1–6, VREFINT, MCU-hő; 100 Hz-es átlag → `led_app_set_meas`, 10 Hz → drain-diagnosztika. A VDDA a VREFINT-ből |
| Osztók (a KiCad-rajzból) | V_RAIL × 11 (100k/10k), VIN × 16 (150k/10k), drain × 9,39 (470k/56k), VBUS × 2, T: MCP9701A (400 mV + 19,5 mV/°C) |
| DRV_EN (PB12) | csak érvényes HW-ID-vel (1 = LED, 15 = firmware-ből) **és** a vezérlő beállítása után (D128) megy fel |
| Állapot-LED (PC13) | lassú villogás: nincs node-ID · folyamatos: működik · dupla villanás: hiba · gyors: azonosítás |

## Hardveren ellenőrizendő (első élesztés)

1. `bash ms.sh probe` → STM32L43x, 256 KB; a UART-on az indulósor: **HSE** és **HW-ID 1**.
2. CAN a vezérlővel (a vezérlőn JP2/JP3 kell): a vezérlő `list` parancsa mutatja a modult; `cfg <node> …`.
3. Terhelés nélkül, majd kis árammal: a PWM a gate-driverek bemenetén (szkóp), a fázistolás, a CH2/CH5 a periódus végén.
4. Túláram: alacsony küszöbbel (`trip` regiszter) kipróbálni, hogy a break lekapcsol, és új parancs visszakapcsol.
5. Kimérendő (a `modul-fw` README-je szerint is): holtidő, drain-küszöbök, **az önteszt csúcsárama** – itt
   egyszerűsítve: 30 ms alatt a legnagyobb I_SENSE-minta, ha a csatorna kitöltése ≥ 10 % (ha közben más csatorna is
   világít, a csúcs azt is tartalmazhatja). Pontosabb: időzítő-triggerelt ADC a csatorna impulzusának közepén.

**Relémodul:** UART-on „tekercs 24 V” és a VIN ≈ a táp (× 16-os osztó); `cfg` után egy relé BE → a COIL-láb
alacsony, a relé hallhatóan húz; reteszelt párnál irányváltáskor a holtidő (alapból 500 ms) kivárva. 24 V nélkül a
„nincs tekercsfeszültség” jelző (NO_COIL_V) és EMCY.

**Bemeneti modul:** a bemenetek nyitva 1-et olvasnak (felhúzás), rövidre zárva 0-t; analóg módban a lábon mért mV;
a HDC3020 hőmérséklete és páratartalma a 5 s-os állapotsorban.

## Még nincs benne
- CAN-bootloader (#37): az `MP_NMT_BOOTLOADER` most csak újraindít. A bootloaderhez az alkalmazás a flash egy
  későbbi címére kerül (linker-szkript), és a `modfw` partícióból (D137) kapja a képet.
- Relé- és bemeneti modul (#38): lefordul (2026-12-08), **hardveren még nincs kipróbálva**. A bemeneti modulnál
  az osztó (R350–R356) beállítása a vezérlőből: most a lábon mért mV megy, a szorzót a vezérlő/HA számolja.
