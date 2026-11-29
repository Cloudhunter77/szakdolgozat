/* Vezérlő – színkeverés (lásd vz_color.h) */
#include "vz_color.h"

#include <math.h>

#include "mp_led.h"

static float clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

static void normalize_max(float rgb[3])
{
    float m = rgb[0];
    if (rgb[1] > m) m = rgb[1];
    if (rgb[2] > m) m = rgb[2];
    if (m <= 0.0f) {
        rgb[0] = rgb[1] = rgb[2] = 0.0f;
        return;
    }
    for (int i = 0; i < 3; i++) rgb[i] = clamp01(rgb[i] / m);
}

static float srgb_to_linear(float c)
{
    return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f);
}

void vz_hs_to_rgb(float hue01, float sat01, float rgb[3])
{
    float h = (hue01 - floorf(hue01)) * 6.0f;
    float s = clamp01(sat01);
    int i = (int)h;
    float f = h - (float)i;
    float p = 1.0f - s, q = 1.0f - s * f, t = 1.0f - s * (1.0f - f);
    float r, g, b;
    switch (i % 6) {
    case 0: r = 1; g = t; b = p; break;
    case 1: r = q; g = 1; b = p; break;
    case 2: r = p; g = 1; b = t; break;
    case 3: r = p; g = q; b = 1; break;
    case 4: r = t; g = p; b = 1; break;
    default: r = 1; g = p; b = q; break;
    }
    rgb[0] = srgb_to_linear(r);
    rgb[1] = srgb_to_linear(g);
    rgb[2] = srgb_to_linear(b);
    normalize_max(rgb);
}

void vz_xy_to_rgb(float x, float y, float rgb[3])
{
    if (y <= 0.0001f) {
        rgb[0] = rgb[1] = rgb[2] = 0.0f;
        return;
    }
    float X = x / y, Y = 1.0f, Z = (1.0f - x - y) / y;
    rgb[0] = 3.2406f * X - 1.5372f * Y - 0.4986f * Z;
    rgb[1] = -0.9689f * X + 1.8758f * Y + 0.0415f * Z;
    rgb[2] = 0.0557f * X - 0.2040f * Y + 1.0570f * Z;
    for (int i = 0; i < 3; i++) {
        if (rgb[i] < 0.0f) rgb[i] = 0.0f; /* az sRGB színháromszögén kívül: a legközelebbi kiadható */
    }
    normalize_max(rgb);
}

void vz_ct_to_xy(float T, float *x, float *y)
{
    /* Kim et al. (2002) köbös közelítése a Planck-görbére, 1667–25000 K */
    if (T < 1667.0f) T = 1667.0f;
    if (T > 25000.0f) T = 25000.0f;
    float t = 1000.0f / T, t2 = t * t, t3 = t2 * t;
    float xc = T <= 4000.0f ? -0.2661239f * t3 - 0.2343589f * t2 + 0.8776956f * t + 0.179910f
                            : -3.0258469f * t3 + 2.1070379f * t2 + 0.2226347f * t + 0.240390f;
    float x2 = xc * xc, x3 = x2 * xc;
    float yc;
    if (T <= 2222.0f) {
        yc = -1.1063814f * x3 - 1.34811020f * x2 + 2.18555832f * xc - 0.20219683f;
    } else if (T <= 4000.0f) {
        yc = -0.9549476f * x3 - 1.37418593f * x2 + 2.09137015f * xc - 0.16748867f;
    } else {
        yc = 3.0817580f * x3 - 5.87338670f * x2 + 3.75112997f * xc - 0.37001483f;
    }
    *x = xc;
    *y = yc;
}

uint8_t vz_mix(const vz_group_t *g, const vz_light_state_t *s, uint16_t out[3])
{
    uint8_t n = vz_group_channels(g);
    float lvl = 0.0f;
    if (s->on) {
        uint8_t level = s->level < 1 ? 1 : s->level > 254 ? 254 : s->level;
        lvl = mp_led_p_to_light((float)level / 254.0f);
    }
    float w[3] = {0, 0, 0};

    switch (g->type) {
    case VZ_LIGHT_MONO:
        w[0] = 1.0f;
        break;
    case VZ_LIGHT_CCT: {
        float mw = 1e6f / (float)(g->kelvin_warm ? g->kelvin_warm : 2700u);
        float mc = 1e6f / (float)(g->kelvin_cold ? g->kelvin_cold : 6500u);
        float m = s->mode == VZ_COLOR_CT && s->mireds ? (float)s->mireds : (mw + mc) / 2.0f;
        /* 0 = meleg vég, 1 = hideg vég. A Matter egész miredet küld (3000 K = 333,3 → 333): 1 mireden belül a
         * végpontra igazítjuk, különben a másik szalag halványan derengene */
        float cold = m >= mw - 1.0f ? 0.0f : m <= mc + 1.0f ? 1.0f : (mw - m) / (mw - mc);
        w[0] = 1.0f - cold;
        w[1] = cold;
        if (!g->cct_constant) {
            float mx = w[0] > w[1] ? w[0] : w[1];
            w[0] /= mx;
            w[1] /= mx;
        }
        break;
    }
    case VZ_LIGHT_RGB:
        if (s->mode == VZ_COLOR_HS) {
            vz_hs_to_rgb((float)s->hue / 65536.0f, (float)s->sat / 254.0f, w);
        } else if (s->mode == VZ_COLOR_XY) {
            vz_xy_to_rgb((float)s->x / 65536.0f, (float)s->y / 65536.0f, w);
        } else {
            float x, y;
            vz_ct_to_xy(s->mireds ? 1e6f / (float)s->mireds : 4000.0f, &x, &y);
            vz_xy_to_rgb(x, y, w);
        }
        break;
    default:
        return 0;
    }
    for (uint8_t i = 0; i < n; i++) out[i] = mp_led_light_to_u16(lvl * w[i]);
    return n;
}
