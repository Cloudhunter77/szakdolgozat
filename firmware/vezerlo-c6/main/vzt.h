/*
 * Vezérlő – a modulbusz feladata („vzt”). Egyedül ez a feladat nyúl a vz_bridge-hez (vezerlo-core):
 *   - a CAN-kereteket (TWAI0) és a virtuális modulok kereteit a vz_rx()-be adja, 5 ms-onként vz_tick();
 *   - a Matter-oldal parancsait (lámpa, relé) egy sorból veszi – a Matter-szál sosem vár rá;
 *   - a vz_bridge eseményeit a Matter-oldalnak (mb_*, matter_bridge.cpp) adja tovább – azok a CHIP-zárral futnak.
 * A modulokat a Matter-oldal a UID32-jükkel azonosítja (a node-ID a buszon újraosztható).
 */
#ifndef VZT_H
#define VZT_H

#include <stdbool.h>
#include <stdint.h>

#include "vz_bridge.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VZT_MAX_SIM 2

void vzt_start(void);

/* Matter → modul (nem blokkol; false, ha a sor tele van) */
bool vzt_light(uint32_t uid32, uint8_t group, const vz_light_state_t *s, uint16_t transition_ds);
bool vzt_relay(uint32_t uid32, uint8_t k, bool on);
void vzt_set_ha_online(bool online);

/* Függvény futtatása a vzt-feladatban, és megvárja (konzol). */
typedef void (*vzt_fn_t)(vz_bridge_t *b, void *arg);
bool vzt_call(vzt_fn_t fn, void *arg, uint32_t timeout_ms);

/* NVS: a modulok beállítása szövegként (UID32 szerint) és a helyi szabályok */
bool vzt_cfg_load(uint32_t uid32, char *buf, size_t len);
void vzt_cfg_store(uint32_t uid32, const char *text);
void vzt_cfg_erase(uint32_t uid32);

/* Virtuális modul (a LED-modul firmware-logikája a C6-on, CAN nélkül). Hívás a vzt-feladatban (vzt_call). */
int vzt_sim_add_led(vz_bridge_t *b, bool persist); /* visszaadja az indexét, vagy -1 */
void vzt_sim_print(void);
void vzt_sim_set_verbose(bool on);
void vzt_sim_clear_nvs(void);
uint32_t vzt_sim_uid32(int i);

/* A LED-modul legutóbbi mérése (TPDO2) és a kora; false, ha még nem jött. Hívás a vzt-feladatban. */
bool vzt_led_meas(uint32_t uid32, mp_led_meas_t *m, uint32_t *age_ms);
/* A bemeneti modul legutóbbi környezeti mérése (HDC3020): 0,01 °C, 0,01 % RH */
bool vzt_input_env(uint32_t uid32, int16_t *temp_cdeg, uint16_t *rh_cpct, uint32_t *age_ms);

/* A Matter-oldal (matter_bridge.cpp) – a vzt-feladatból hívva */
void mb_on_configured(uint32_t uid32, uint8_t node, const vz_cfg_t *cfg);
void mb_on_reachable(uint32_t uid32, bool reachable);
void mb_on_local(uint32_t uid32, uint8_t hw_type, uint8_t index, bool on);
void mb_on_gesture(uint32_t uid32, uint8_t input, vz_gesture_t g, uint8_t count);
/* a modul (újra)indulásakor: a Matter-attribútumokban tárolt utolsó állapot (D22) */
bool mb_get_light(uint32_t uid32, uint8_t group, vz_light_state_t *s);
bool mb_get_relay(uint32_t uid32, uint8_t k, bool *on);

#ifdef __cplusplus
}
#endif

#endif /* VZT_H */
