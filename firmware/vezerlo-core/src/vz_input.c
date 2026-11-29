/* Vezérlő – gesztusok és helyi szabályok (lásd vz_input.h) */
#include "vz_input.h"

#include <stdio.h>
#include <string.h>

#include "vz_config.h"

static void emit(vz_gesture_cb cb, void *ctx, uint8_t i, vz_gesture_t g, uint8_t n)
{
    if (cb) cb(ctx, i, g, n);
}

void vz_input_edge(vz_input_state_t *s, const uint8_t *type, const mp_input_edge_t *e, uint32_t now_ms,
                   vz_gesture_cb cb, void *ctx)
{
    if (s->seq_valid && (uint8_t)(e->seq - s->last_seq) != 1u) s->lost++;
    s->last_seq = e->seq;
    s->seq_valid = true;
    uint8_t i = e->input;
    uint8_t bit = (uint8_t)(1u << i);
    bool was = (s->state & bit) != 0;
    s->state = e->all;
    if (i >= MP_INPUT_COUNT) return;

    switch (type[i]) {
    case VZ_IN_BUTTON: {
        vz_btn_t *b = &s->b[i];
        if (e->state && !b->pressed) {
            b->pressed = true;
            b->long_sent = false;
            b->press_ms = now_ms;
            b->press_mt = e->time;
            if (!(b->count && now_ms - b->release_ms < VZ_MULTI_MS)) b->count = 0;
            b->count++;
            emit(cb, ctx, i, VZ_G_PRESS, b->count);
        } else if (!e->state && b->pressed) {
            b->pressed = false;
            uint16_t dur = (uint16_t)(e->time - b->press_mt);
            if (!b->long_sent && dur >= VZ_LONG_MS) {
                emit(cb, ctx, i, VZ_G_LONG_PRESS, 1); /* a tick még nem vette észre */
                b->long_sent = true;
            }
            if (b->long_sent) {
                emit(cb, ctx, i, VZ_G_LONG_RELEASE, 1);
                b->count = 0;
            } else {
                emit(cb, ctx, i, VZ_G_SHORT_RELEASE, b->count);
                b->release_ms = now_ms;
            }
        }
        break;
    }
    case VZ_IN_SWITCH:
    case VZ_IN_CONTACT:
    case VZ_IN_MOTION:
        if (e->state != was || !s->seq_valid) emit(cb, ctx, i, e->state ? VZ_G_ON : VZ_G_OFF, 1);
        break;
    default:
        break;
    }
}

void vz_input_tick(vz_input_state_t *s, const uint8_t *type, uint32_t now_ms, vz_gesture_cb cb, void *ctx)
{
    for (uint8_t i = 0; i < MP_INPUT_COUNT; i++) {
        if (type[i] != VZ_IN_BUTTON) continue;
        vz_btn_t *b = &s->b[i];
        if (b->pressed && !b->long_sent && now_ms - b->press_ms >= VZ_LONG_MS) {
            b->long_sent = true;
            emit(cb, ctx, i, VZ_G_LONG_PRESS, 1);
        }
        if (!b->pressed && b->count && now_ms - b->release_ms >= VZ_MULTI_MS) {
            emit(cb, ctx, i, VZ_G_MULTI_COMPLETE, b->count);
            b->count = 0;
        }
    }
}

/* ---- szabályok ---- */

static const char *const trig_names[] = {"short", "double", "long", "on", "off"};
static const char *const act_names[] = {"toggle", "on", "off"};

static int find(const char *const *names, int n, const char *s, size_t len)
{
    for (int i = 0; i < n; i++) {
        if (strlen(names[i]) == len && !strncmp(names[i], s, len)) return i;
    }
    return -1;
}

static int fail(char *err, size_t errlen, const char *tok, const char *msg)
{
    if (err && errlen) snprintf(err, errlen, "„%s”: %s", tok, msg);
    return -1;
}

/* „3.0:short=toggle:5.1” */
static int parse_rule(const char *tok, vz_rule_t *r, char *err, size_t errlen)
{
    unsigned in_node, input, out_node, out_index;
    char trig[8], act[8];
    int used = 0;
    if (sscanf(tok, "%3u.%1u:%7[a-z]=%7[a-z]:%3u.%2u%n", &in_node, &input, trig, act, &out_node, &out_index,
               &used) != 6 || tok[used]) {
        return fail(err, errlen, tok, "alakja: modul.bemenet:feltétel=művelet:modul.szám, pl. 3.0:short=toggle:5.1");
    }
    int t = find(trig_names, 5, trig, strlen(trig));
    int a = find(act_names, 3, act, strlen(act));
    if (t < 0) return fail(err, errlen, tok, "a feltétel short, double, long, on vagy off");
    if (a < 0) return fail(err, errlen, tok, "a művelet toggle, on vagy off");
    if (in_node < 1 || in_node > 127 || out_node < 1 || out_node > 127) return fail(err, errlen, tok, "a modul 1–127");
    if (input >= MP_INPUT_COUNT) return fail(err, errlen, tok, "a bemenet 0–6 (IN0–IN6)");
    if (out_index < 1 || out_index > 6) return fail(err, errlen, tok, "a lámpa / relé száma 1-től");
    *r = (vz_rule_t){(uint8_t)in_node, (uint8_t)input, (uint8_t)t, (uint8_t)a, (uint8_t)out_node, (uint8_t)out_index};
    return 0;
}

int vz_rules_parse(const char *text, vz_rule_t *rules, uint8_t max, uint8_t *count, char *err, size_t errlen)
{
    if (err && errlen) err[0] = 0;
    uint8_t n = 0;
    const char *p = text;
    char tok[40];
    while (*p) {
        while (*p == ' ' || *p == ',' || *p == '\n') p++;
        if (!*p) break;
        size_t len = 0;
        while (p[len] && p[len] != ' ' && p[len] != ',' && p[len] != '\n') len++;
        if (len >= sizeof(tok)) return fail(err, errlen, "?", "túl hosszú szabály");
        memcpy(tok, p, len);
        tok[len] = 0;
        p += len;
        if (n >= max) return fail(err, errlen, tok, "túl sok szabály");
        if (parse_rule(tok, &rules[n], err, errlen)) return -1;
        n++;
    }
    *count = n;
    return 0;
}

bool vz_rule_matches(const vz_rule_t *r, uint8_t node, uint8_t input, vz_gesture_t g, uint8_t count)
{
    if (r->in_node != node || r->input != input) return false;
    switch (r->trigger) {
    case VZ_TRIG_SHORT: return g == VZ_G_MULTI_COMPLETE && count == 1;
    case VZ_TRIG_DOUBLE: return g == VZ_G_MULTI_COMPLETE && count == 2;
    case VZ_TRIG_LONG: return g == VZ_G_LONG_PRESS;
    case VZ_TRIG_ON: return g == VZ_G_ON;
    case VZ_TRIG_OFF: return g == VZ_G_OFF;
    default: return false;
    }
}
