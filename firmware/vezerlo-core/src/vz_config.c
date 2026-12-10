/* Vezérlő – a LED-modul beállítása szövegként (lásd vz_config.h) */
#include "vz_config.h"

#include "mp_led.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fail(char *err, size_t errlen, const char *fmt, ...)
{
    if (err && errlen) {
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(err, errlen, fmt, ap);
        va_end(ap);
    }
    return -1;
}

/* Előjel nélküli decimális szám; *p a szám utánra lép. false, ha nincs szám vagy túl nagy. */
static bool num(const char **p, unsigned long max, unsigned long *out)
{
    const char *s = *p;
    if (*s < '0' || *s > '9') return false;
    unsigned long v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10u + (unsigned long)(*s - '0');
        if (v > max) return false;
        s++;
    }
    *p = s;
    *out = v;
    return true;
}

/* „N=érték” vagy „érték” (mindre): idx = -1, ha mindre */
static bool indexed(const char *s, unsigned long nmax, unsigned long vmax, int *idx, unsigned long *val)
{
    const char *p = s;
    unsigned long a, b;
    if (!num(&p, 100000, &a)) return false;
    if (*p == '=') {
        p++;
        if (a < 1 || a > nmax || !num(&p, vmax, &b) || *p) return false;
        *idx = (int)a - 1;
        *val = b;
        return true;
    }
    if (*p || a > vmax) return false;
    *idx = -1;
    *val = a;
    return true;
}

static bool overlaps(const vz_led_cfg_t *c, uint8_t first, uint8_t n)
{
    for (uint8_t g = 0; g < c->ngroups; g++) {
        uint8_t f = c->groups[g].first, m = vz_group_channels(&c->groups[g]);
        if (first < f + m && f < first + n) return true;
    }
    return false;
}

static int parse_token(const char *tok, vz_led_cfg_t *c, char *err, size_t errlen)
{
    const char *colon = strchr(tok, ':');
    if (!colon) return fail(err, errlen, "„%s”: hiányzik a „:”", tok);
    size_t klen = (size_t)(colon - tok);
    const char *v = colon + 1;
    char key[8] = {0};
    if (klen >= sizeof(key)) return fail(err, errlen, "„%s”: ismeretlen kulcs", tok);
    memcpy(key, tok, klen);

    if (!strcmp(key, "mono") || !strcmp(key, "cct") || !strcmp(key, "cctc") || !strcmp(key, "rgb")) {
        if (c->ngroups >= VZ_MAX_GROUPS) return fail(err, errlen, "túl sok lámpa (legfeljebb %d)", VZ_MAX_GROUPS);
        vz_group_t g = {0};
        g.type = !strcmp(key, "mono") ? VZ_LIGHT_MONO : !strcmp(key, "rgb") ? VZ_LIGHT_RGB : VZ_LIGHT_CCT;
        g.cct_constant = !strcmp(key, "cctc");
        const char *p = v;
        unsigned long a, b = 0;
        if (!num(&p, 6, &a) || a < 1) return fail(err, errlen, "„%s”: a csatorna 1–6 lehet", tok);
        if (*p == '-') {
            p++;
            if (!num(&p, 6, &b)) return fail(err, errlen, "„%s”: hibás csatornatartomány", tok);
        } else {
            b = a;
        }
        uint8_t n = vz_group_channels(&g);
        if (b != a + n - 1u) {
            return fail(err, errlen, "„%s”: a(z) %s %u csatornát foglal (pl. %s:%lu-%lu)", tok, key, n, key, a,
                        a + n - 1u);
        }
        if (b > 6) return fail(err, errlen, "„%s”: túllóg a 6. csatornán", tok);
        if (g.type == VZ_LIGHT_CCT && (a % 2u) != 1u) {
            return fail(err, errlen, "„%s”: a CCT szalag egy blokkra kerül (1-2, 3-4 vagy 5-6)", tok);
        }
        g.first = (uint8_t)(a - 1u);
        if (g.type == VZ_LIGHT_CCT) {
            g.kelvin_warm = 2700;
            g.kelvin_cold = 6500;
            if (*p == '@') {
                p++;
                unsigned long w, k;
                if (!num(&p, 20000, &w) || *p != '/' || (p++, !num(&p, 20000, &k)) || w < 1000 || k <= w) {
                    return fail(err, errlen, "„%s”: a színhőmérséklet alakja @meleg/hideg, pl. @3000/6000", tok);
                }
                g.kelvin_warm = (uint16_t)w;
                g.kelvin_cold = (uint16_t)k;
            }
        }
        if (*p) return fail(err, errlen, "„%s”: fölösleges karakterek: „%s”", tok, p);
        if (overlaps(c, g.first, n)) return fail(err, errlen, "„%s”: a csatorna már egy másik lámpáé", tok);
        c->groups[c->ngroups++] = g;
        return 0;
    }

    int idx;
    unsigned long val;
    if (!strcmp(key, "limit") || !strcmp(key, "trip")) {
        const char *p = v;
        bool lim = key[0] == 'l';
        unsigned long lo = lim ? 100 : 1000, hi = lim ? 15000 : 25000;
        if (!num(&p, 100000, &val) || *p || val < lo || val > hi) {
            return fail(err, errlen, "„%s”: %lu–%lu mA lehet", tok, lo, hi);
        }
        if (lim) c->current_limit_ma = (uint16_t)val;
        else c->trip_ma = (uint16_t)val;
        return 0;
    }
    if (!strcmp(key, "max")) {
        if (!indexed(v, 6, 10000, &idx, &val)) return fail(err, errlen, "„%s”: max:mA vagy max:N=mA (≤ 10000)", tok);
        for (int ch = 0; ch < 6; ch++) {
            if (idx < 0 || idx == ch) c->ch_max_ma[ch] = (uint16_t)val;
        }
        return 0;
    }
    if (!strcmp(key, "fuse")) {
        if (!indexed(v, 3, 20000, &idx, &val)) return fail(err, errlen, "„%s”: fuse:mA vagy fuse:B=mA (B = 1–3)", tok);
        for (int b = 0; b < 3; b++) {
            if (idx < 0 || idx == b) c->block_fuse_ma[b] = (uint16_t)val;
        }
        return 0;
    }
    if (!strcmp(key, "dead")) {
        if (!indexed(v, 6, 799, &idx, &val)) return fail(err, errlen, "„%s”: dead:v vagy dead:N=v (< 800)", tok);
        for (int ch = 0; ch < 6; ch++) {
            if (idx < 0 || idx == ch) c->deadtime[ch] = (uint16_t)val;
        }
        return 0;
    }
    return fail(err, errlen, "„%s”: ismeretlen kulcs (mono, cct, cctc, rgb, limit, trip, max, fuse, dead)", tok);
}

typedef int (*token_fn)(const char *tok, void *cfg, char *err, size_t errlen);

static int tokens(const char *text, token_fn fn, void *cfg, char *err, size_t errlen)
{
    if (err && errlen) err[0] = 0;
    const char *p = text;
    char tok[48];
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == ',' || *p == '\n') p++;
        if (!*p) break;
        size_t n = 0;
        while (p[n] && p[n] != ' ' && p[n] != '\t' && p[n] != ',' && p[n] != '\n') n++;
        if (n >= sizeof(tok)) return fail(err, errlen, "túl hosszú elem");
        memcpy(tok, p, n);
        tok[n] = 0;
        p += n;
        if (fn(tok, cfg, err, errlen)) return -1;
    }
    return 0;
}

static int led_token(const char *tok, void *cfg, char *err, size_t errlen)
{
    return parse_token(tok, (vz_led_cfg_t *)cfg, err, errlen);
}

int vz_led_cfg_parse(const char *text, vz_led_cfg_t *cfg, char *err, size_t errlen)
{
    vz_led_cfg_t c;
    memset(&c, 0, sizeof(c));
    if (tokens(text, led_token, &c, err, errlen)) return -1;
    *cfg = c;
    return 0;
}

static bool all_same(const uint16_t *v, int n)
{
    for (int i = 1; i < n; i++) {
        if (v[i] != v[0]) return false;
    }
    return true;
}

#define APPEND(...)                                                                                         \
    do {                                                                                                    \
        int w_ = snprintf(buf + pos, pos < len ? len - pos : 0, __VA_ARGS__);                               \
        if (w_ < 0) return -1;                                                                              \
        pos += (size_t)w_;                                                                                  \
    } while (0)

static int fmt_array(char *buf, size_t len, size_t *ppos, const char *key, const uint16_t *v, int n, int base)
{
    size_t pos = *ppos;
    if (all_same(v, n)) {
        if (v[0]) APPEND(" %s:%u", key, v[0]);
    } else {
        for (int i = 0; i < n; i++) {
            if (v[i]) APPEND(" %s:%d=%u", key, i + base, v[i]);
        }
    }
    *ppos = pos;
    return 0;
}

int vz_led_cfg_format(const vz_led_cfg_t *c, char *buf, size_t len)
{
    size_t pos = 0;
    if (len) buf[0] = 0;
    for (uint8_t i = 0; i < c->ngroups; i++) {
        const vz_group_t *g = &c->groups[i];
        unsigned a = g->first + 1u, b = g->first + vz_group_channels(g);
        switch (g->type) {
        case VZ_LIGHT_MONO: APPEND(" mono:%u", a); break;
        case VZ_LIGHT_RGB: APPEND(" rgb:%u-%u", a, b); break;
        case VZ_LIGHT_CCT:
            APPEND(" %s:%u-%u@%u/%u", g->cct_constant ? "cctc" : "cct", a, b, g->kelvin_warm, g->kelvin_cold);
            break;
        default: break;
        }
    }
    if (c->current_limit_ma) APPEND(" limit:%u", c->current_limit_ma);
    if (c->trip_ma) APPEND(" trip:%u", c->trip_ma);
    if (fmt_array(buf, len, &pos, "max", c->ch_max_ma, 6, 1) || fmt_array(buf, len, &pos, "fuse", c->block_fuse_ma, 3, 1) ||
        fmt_array(buf, len, &pos, "dead", c->deadtime, 6, 1)) {
        return -1;
    }
    if (pos >= len) return -1;
    if (pos && buf[0] == ' ') { /* a kezdő szóköz le */
        memmove(buf, buf + 1, pos);
        pos--;
    }
    return (int)pos;
}

/* ---- relémodul ---- */

/* „kulcs:érték” szétbontása; false, ha nincs „:” vagy túl hosszú a kulcs */
static bool split(const char *tok, char *key, size_t klen, const char **val)
{
    const char *colon = strchr(tok, ':');
    if (!colon || (size_t)(colon - tok) >= klen) return false;
    memcpy(key, tok, (size_t)(colon - tok));
    key[colon - tok] = 0;
    *val = colon + 1;
    return true;
}

static int relay_token(const char *tok, void *cfgp, char *err, size_t errlen)
{
    vz_relay_cfg_t *c = cfgp;
    char key[8];
    const char *v;
    if (!split(tok, key, sizeof(key), &v)) return fail(err, errlen, "„%s”: kulcs:érték alakban kell", tok);
    int idx;
    unsigned long val;
    if (!strcmp(key, "pair")) {
        if (!strcmp(v, "1-2")) c->interlock |= 1u;
        else if (!strcmp(v, "3-4")) c->interlock |= 2u;
        else return fail(err, errlen, "„%s”: reteszelt pár csak 1-2 vagy 3-4 lehet", tok);
        return 0;
    }
    if (!strcmp(key, "max")) {
        if (!indexed(v, MP_RELAY_COUNT, 86400000ul, &idx, &val)) {
            return fail(err, errlen, "„%s”: max:ms vagy max:K=ms (K = 1–4, ≤ 1 nap)", tok);
        }
        for (int k = 0; k < (int)MP_RELAY_COUNT; k++) {
            if (idx < 0 || idx == k) c->max_on_ms[k] = (uint32_t)val;
        }
        return 0;
    }
    if (!strcmp(key, "dead")) {
        const char *p = v;
        if (!num(&p, 10000, &val) || *p || val < 50) return fail(err, errlen, "„%s”: 50–10000 ms lehet", tok);
        c->deadtime_ms = (uint16_t)val;
        return 0;
    }
    return fail(err, errlen, "„%s”: ismeretlen kulcs (pair, max, dead)", tok);
}

int vz_relay_cfg_parse(const char *text, vz_relay_cfg_t *cfg, char *err, size_t errlen)
{
    vz_relay_cfg_t c;
    memset(&c, 0, sizeof(c));
    if (tokens(text, relay_token, &c, err, errlen)) return -1;
    *cfg = c;
    return 0;
}

int vz_relay_cfg_format(const vz_relay_cfg_t *c, char *buf, size_t len)
{
    size_t pos = 0;
    if (len) buf[0] = 0;
    if (c->interlock & 1u) APPEND(" pair:1-2");
    if (c->interlock & 2u) APPEND(" pair:3-4");
    bool same = true;
    for (int k = 1; k < (int)MP_RELAY_COUNT; k++) same &= c->max_on_ms[k] == c->max_on_ms[0];
    for (int k = 0; k < (int)MP_RELAY_COUNT; k++) {
        if (same) {
            if (c->max_on_ms[0]) APPEND(" max:%lu", (unsigned long)c->max_on_ms[0]);
            break;
        }
        if (c->max_on_ms[k]) APPEND(" max:%d=%lu", k + 1, (unsigned long)c->max_on_ms[k]);
    }
    if (c->deadtime_ms) APPEND(" dead:%u", c->deadtime_ms);
    if (pos >= len) return -1;
    if (pos && buf[0] == ' ') {
        memmove(buf, buf + 1, pos);
        pos--;
    }
    return (int)pos;
}

/* ---- bemeneti modul ---- */

static const char *const in_names[] = {"off", "btn", "switch", "door", "pir", "analog"};

static int input_token(const char *tok, void *cfgp, char *err, size_t errlen)
{
    vz_input_cfg_t *c = cfgp;
    char key[8];
    const char *v;
    if (!split(tok, key, sizeof(key), &v)) return fail(err, errlen, "„%s”: kulcs:érték alakban kell", tok);
    unsigned long n, val;
    int idx;
    for (int t = 0; t < (int)(sizeof(in_names) / sizeof(in_names[0])); t++) {
        if (strcmp(key, in_names[t])) continue;
        const char *p = v;
        if (!num(&p, MP_INPUT_COUNT - 1u, &n)) return fail(err, errlen, "„%s”: a bemenet IN0–IN6 (0–6)", tok);
        if (t == VZ_IN_ANALOG && *p == '@') {
            p++;
            if (!num(&p, 30000, &val)) return fail(err, errlen, "„%s”: analog:N@mV", tok);
            c->analog_delta[n] = (uint16_t)val;
        }
        if (*p) return fail(err, errlen, "„%s”: fölösleges karakterek: „%s”", tok, p);
        if (c->type[n] != VZ_IN_OFF && t != VZ_IN_OFF) {
            return fail(err, errlen, "„%s”: az IN%lu már be van állítva", tok, n);
        }
        c->type[n] = (uint8_t)t;
        return 0;
    }
    if (!strcmp(key, "inv")) {
        const char *p = v;
        if (!num(&p, MP_INPUT_COUNT - 1u, &n) || *p) return fail(err, errlen, "„%s”: inv:N (0–6)", tok);
        c->invert |= (uint8_t)(1u << n);
        return 0;
    }
    if (!strcmp(key, "deb")) {
        const char *p = v;
        unsigned long a;
        if (num(&p, 5000, &a) && !*p && a >= 1) {
            for (int i = 0; i < (int)MP_INPUT_COUNT; i++) c->debounce_ms[i] = (uint16_t)a;
            return 0;
        }
        p = v;
        if (num(&p, MP_INPUT_COUNT - 1u, &n) && *p == '=') {
            p++;
            if (num(&p, 5000, &val) && !*p && val >= 1) {
                c->debounce_ms[n] = (uint16_t)val;
                return 0;
            }
        }
        (void)idx;
        return fail(err, errlen, "„%s”: deb:ms vagy deb:N=ms (1–5000 ms)", tok);
    }
    if (!strcmp(key, "env")) {
        const char *p = v;
        if (!num(&p, 3600, &val) || *p) return fail(err, errlen, "„%s”: env:s (0–3600)", tok);
        c->env_period_s = (uint16_t)val;
        c->env_set = true;
        return 0;
    }
    return fail(err, errlen, "„%s”: ismeretlen kulcs (btn, switch, door, pir, analog, off, inv, deb, env)", tok);
}

uint8_t vz_input_invert_mask(const vz_input_cfg_t *cfg)
{
    uint8_t def = 0;
    for (unsigned i = 0; i < MP_INPUT_COUNT; i++) {
        uint8_t t = cfg->type[i];
        if (t == VZ_IN_BUTTON || t == VZ_IN_SWITCH || t == VZ_IN_CONTACT) def |= (uint8_t)(1u << i);
    }
    return (uint8_t)(def ^ cfg->invert);
}

int vz_input_cfg_parse(const char *text, vz_input_cfg_t *cfg, char *err, size_t errlen)
{
    vz_input_cfg_t c;
    memset(&c, 0, sizeof(c));
    if (tokens(text, input_token, &c, err, errlen)) return -1;
    *cfg = c;
    return 0;
}

int vz_input_cfg_format(const vz_input_cfg_t *c, char *buf, size_t len)
{
    size_t pos = 0;
    if (len) buf[0] = 0;
    for (int i = 0; i < (int)MP_INPUT_COUNT; i++) {
        if (c->type[i] == VZ_IN_OFF || c->type[i] >= sizeof(in_names) / sizeof(in_names[0])) continue;
        APPEND(" %s:%d", in_names[c->type[i]], i);
        if (c->type[i] == VZ_IN_ANALOG && c->analog_delta[i]) APPEND("@%u", c->analog_delta[i]);
    }
    for (int i = 0; i < (int)MP_INPUT_COUNT; i++) {
        if (c->invert & (1u << i)) APPEND(" inv:%d", i);
    }
    if (fmt_array(buf, len, &pos, "deb", c->debounce_ms, (int)MP_INPUT_COUNT, 0)) return -1;
    if (c->env_set) APPEND(" env:%u", c->env_period_s);
    if (pos >= len) return -1;
    if (pos && buf[0] == ' ') {
        memmove(buf, buf + 1, pos);
        pos--;
    }
    return (int)pos;
}

/* ---- bármelyik típus ---- */

int vz_cfg_parse(uint8_t hw_type, const char *text, vz_cfg_t *cfg, char *err, size_t errlen)
{
    vz_cfg_t c;
    memset(&c, 0, sizeof(c));
    c.hw_type = hw_type;
    int r;
    switch (hw_type) {
    case MP_HW_TYPE_LED: r = vz_led_cfg_parse(text, &c.u.led, err, errlen); break;
    case MP_HW_TYPE_RELAY_24V:
    case MP_HW_TYPE_RELAY_12V: r = vz_relay_cfg_parse(text, &c.u.relay, err, errlen); break;
    case MP_HW_TYPE_INPUT: r = vz_input_cfg_parse(text, &c.u.input, err, errlen); break;
    default: return fail(err, errlen, "ismeretlen modultípus (%u)", hw_type);
    }
    if (r) return r;
    *cfg = c;
    return 0;
}

int vz_cfg_format(const vz_cfg_t *c, char *buf, size_t len)
{
    switch (c->hw_type) {
    case MP_HW_TYPE_LED: return vz_led_cfg_format(&c->u.led, buf, len);
    case MP_HW_TYPE_RELAY_24V:
    case MP_HW_TYPE_RELAY_12V: return vz_relay_cfg_format(&c->u.relay, buf, len);
    case MP_HW_TYPE_INPUT: return vz_input_cfg_format(&c->u.input, buf, len);
    default: return -1;
    }
}
