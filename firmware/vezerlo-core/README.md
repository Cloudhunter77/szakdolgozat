# Vezérlő-mag (ESP32-C6) – hardver- és Matter-független rész

A vezérlő firmware-ének az a része, ami nem függ sem az ESP-IDF-től, sem az ESP-Matter-től (#36): a modulbusz
kezelése, a beállítások, a színkeverés. A Matter-réteg (bridged endpointok, attribútum-callbackek) és a TWAI-meghajtó
erre épül majd a `matter-c6`-ban. Protokoll: [`../modul-protokoll`](../modul-protokoll), spec:
`docs/kontextus/MODUL-PROTOKOLL.md`.

| Fájl | Mi |
|---|---|
| `include/vz_color.h`, `src/vz_color.c` | színkeverés (D131): Matter OnOff + CurrentLevel + ColorMode (CT / HS / XY) → csatornánkénti érzeti érték; CCT: max. fényerős (D16) vagy állandó összfényű keverés; RGB: HS → sRGB, XY → lineáris sRGB, CT → xy (Kim-féle közelítés) |
| `include/vz_config.h`, `src/vz_config.c` | a LED-modul beállítása szövegként (D128) – ez kerül az NVS-be, és ezt adja meg a felhasználó; magyar hibaüzenetek |
| `include/vz_input.h`, `src/vz_input.c` | a bemeneti modul éleiből gesztusok (rövid / dupla / hosszú nyomás, BE/KI – a Matter Generic Switch szerint) és a helyi szabályok (D132) |
| `include/vz_bridge.h`, `src/vz_bridge.c` | mp_master + modulonkénti sor: BOOTED után a beállítás leküldése (LED, relé, bemenet), majd a kimenetek utolsó állapota (D22); `vz_light_set()`, `vz_relay_set()`, `vz_set_config()`, `vz_set_rules()`; események a Matter-réteg felé |
| `test/test_vz.c` | keverés, beállítás-szöveg, és a teljes lánc virtuális modulokkal (2 LED, 1 relé, 1 bemeneti – `../modul-fw/core`): gesztusok, helyi szabályok, újraindulások |

```bash
cd firmware/vezerlo-core
make test
```

Példa beállítás: `cct:1-2@3000/6000 rgb:3-5 mono:6 limit:9000 max:3000` – a CH1–2 egy CCT szalag (3000/6000 K),
a CH3–5 egy RGB szalag, a CH6 egyszínű; 9 A-es korlát, csatornánként 3 A teljes kitöltésnél. A Matterben ebből
3 lámpa lesz (a csoportok sorrendjében). Relé: `pair:1-2 max:1=35000`, bemenet: `btn:0 door:1 inv:1`, szabály:
`3.0:short=toggle:5.1`.

Méret (ESP32-C6, `-Os`): a kód a protokoll-könyvtárral együtt ~20 KB flash; RAM: a `vz_bridge_t` ~12 KB (16 modul; `MP_MASTER_MAX_MODULES` 8-ra véve ~6 KB).
