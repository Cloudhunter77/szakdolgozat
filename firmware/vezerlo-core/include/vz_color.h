/*
 * Vezérlő – színkeverés (D131): a Matter-lámpa állapotából csatornánkénti érzeti érték (RPDO1).
 *
 * A keverés lineáris fényben történik, a kimenet az RPDO1 érzeti értéke (CIE L*, mp_led_light_to_u16).
 *   egyszínű: fény = L(fényerő)
 *   CCT:      a két szalag aránya a mired-skálán lineáris; „max” módban (D16) a nagyobbik csatorna 100 %-on,
 *             „állandó” módban a két csatorna összege állandó
 *   RGB:      HS → sRGB → lineáris; XY → lineáris sRGB (D65); CT → xy (Kim-féle közelítés) → lineáris sRGB;
 *             normálva, hogy a legerősebb csatorna 1 legyen
 * L(fényerő): a Matter CurrentLevel (1–254) az érzeti skálán egyenletes: p = level / 254.
 */
#ifndef VZ_COLOR_H
#define VZ_COLOR_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { VZ_LIGHT_NONE = 0, VZ_LIGHT_MONO = 1, VZ_LIGHT_CCT = 2, VZ_LIGHT_RGB = 3 } vz_light_type_t;
typedef enum { VZ_COLOR_CT = 0, VZ_COLOR_HS = 1, VZ_COLOR_XY = 2 } vz_color_mode_t;

/* Egy lámpa (csatornacsoport) a modulon */
typedef struct {
    uint8_t type;        /* vz_light_type_t */
    uint8_t first;       /* első csatorna, 0–5 */
    uint16_t kelvin_warm; /* CCT: az első csatorna (meleg) színhőmérséklete */
    uint16_t kelvin_cold; /* CCT: a második csatorna (hideg) */
    bool cct_constant;    /* CCT: állandó összfény (alapból a D16 szerinti max. fényerős keverés) */
} vz_group_t;

/* A Matter-lámpa állapota (az ESP-Matter attribútumaiból) */
typedef struct {
    bool on;              /* OnOff */
    uint8_t level;        /* LevelControl CurrentLevel, 1–254 */
    uint8_t mode;         /* vz_color_mode_t (ColorControl ColorMode) */
    uint16_t mireds;      /* ColorTemperatureMireds */
    uint16_t hue;         /* EnhancedCurrentHue, 0–65535 = 0–360° (8 bites hue esetén × 256) */
    uint8_t sat;          /* CurrentSaturation, 0–254 */
    uint16_t x, y;        /* CurrentX / CurrentY, × 65536 */
} vz_light_state_t;

static inline uint8_t vz_group_channels(const vz_group_t *g)
{
    return g->type == VZ_LIGHT_RGB ? 3u : g->type == VZ_LIGHT_CCT ? 2u : g->type == VZ_LIGHT_MONO ? 1u : 0u;
}

/* A csoport csatornáinak érzeti értékei (out[0..n-1]); visszatérés: a csatornák száma */
uint8_t vz_mix(const vz_group_t *g, const vz_light_state_t *s, uint16_t out[3]);

/* Segédfüggvények (a tesztekhez is) */
void vz_ct_to_xy(float kelvin, float *x, float *y);
void vz_xy_to_rgb(float x, float y, float rgb[3]); /* lineáris sRGB, max = 1 */
void vz_hs_to_rgb(float hue01, float sat01, float rgb[3]); /* lineáris sRGB, max = 1 */

#ifdef __cplusplus
}
#endif

#endif /* VZ_COLOR_H */
