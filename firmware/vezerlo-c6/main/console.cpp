/*
 * Vezérlő – konzolparancsok (L4 a): felső szintű esp_console-parancsok a beépített USB-n (a CHIP shell a
 * `matter …` alatt marad). `help` = a lista.
 *   list                       modulok és Matter-endpointok
 *   cfg <node> [beállítás…]    a modul beállítása (szöveg, pl. cct:1-2@3000/6000 rgb:3-5) – üresen: kiírja
 *   rules [szabályok…]         helyi szabályok (D132), pl. 3.0:short=toggle:5.1 – üresen: kiírja
 *   forget <node>              a modul endpointjai és beállítása törlődik
 *   sim [led|clear|quiet|verbose]  virtuális LED-modul (a modul firmware-logikája a C6-on) / törlés / a kimenete
 *   ha auto|on|off             a HA-elérhetőség kézi felülírása (a helyi szabályok teszteléséhez)
 *   diag                       VIN, V_BUS, eFuse, CAN-állapot, szabad RAM
 *   vbus on|off                a lánc tápja (KI = minden modul újraindul)
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <lib/core/CHIPError.h>
#include <esp_console.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <lib/shell/Engine.h>
#include <nvs.h>

#include "mb.h"
#include "vh.h"
#include "vzt.h"

extern "C" uint32_t vzt_can_dropped(void);
extern "C" bool vzt_can_ok(void);

static void join(int argc, char **argv, int from, char *out, size_t len)
{
    out[0] = 0;
    for (int i = from; i < argc; i++) {
        if (i > from) strncat(out, " ", len - strlen(out) - 1);
        strncat(out, argv[i], len - strlen(out) - 1);
    }
}

static const char *type_name(uint8_t t)
{
    switch (t) {
    case MP_HW_TYPE_LED: return "LED";
    case MP_HW_TYPE_RELAY_24V: return "relé 24V";
    case MP_HW_TYPE_RELAY_12V: return "relé 12V";
    case MP_HW_TYPE_INPUT: return "bemeneti";
    default: return "?";
    }
}

/* ---- list ---- */

static void do_list(vz_bridge_t *b, void *arg)
{
    (void)arg;
    printf("Modulok (%u):\n", (unsigned)b->master.count);
    for (size_t i = 0; i < b->master.count; i++) {
        const mp_module_t *m = &b->master.modules[i];
        const vz_mod_t *v = &b->mod[i];
        char text[VZ_CFG_TEXT_MAX] = "";
        if (v->has_cfg) vz_cfg_format(&v->cfg, text, sizeof text);
        bool sim = false;
        for (int k = 0; k < VZT_MAX_SIM; k++) sim |= vzt_sim_uid32(k) == m->uid32;
        printf("  node %-3u %-9s UID32 %08lx fw %u.%u %s%s hibák 0x%08lx%s\n      beállítás: %s\n", m->node_id,
               type_name(m->hw_type), (unsigned long)m->uid32, m->fw_major, m->fw_minor,
               m->online ? "online" : "OFFLINE", v->configured ? ", beállítva" : "", (unsigned long)m->err_flags,
               sim ? "  [virtuális]" : "", v->has_cfg ? text : "(nincs – a modul KI marad; cfg <node> …)");
        mp_led_meas_t me;
        uint32_t age;
        int16_t et;
        uint16_t erh;
        if (m->hw_type == MP_HW_TYPE_INPUT && vzt_input_env(m->uid32, &et, &erh, &age)) {
            int t = et < 0 ? -et : et;
            printf("      környezet (%lu s-e): %s%d,%d °C · %u,%u %% RH\n", (unsigned long)(age / 1000u), et < 0 ? "-" : "",
                   t / 100, (t % 100) / 10, erh / 100u, (erh % 100u) / 10u);
        }
        if (m->hw_type == MP_HW_TYPE_LED && vzt_led_meas(m->uid32, &me, &age))
            printf("      mérés (%lu s-e): I %u mA · sín %u mV · VIN %u mV · %d,%d °C\n", (unsigned long)(age / 1000u),
                   me.current_ma, me.rail_mv, me.vin_mv, me.temp / 10, (me.temp < 0 ? -me.temp : me.temp) % 10);
    }
    printf("Helyi szabályok: %u, a HA %s\n", b->nrules, b->ha_online ? "elérhető" : "NEM elérhető (a szabályok futnak)");
}

static CHIP_ERROR cmd_list(int argc, char **argv)
{
    vzt_call(do_list, nullptr, 1000);
    mb_list();
    return CHIP_NO_ERROR;
}

/* ---- cfg ---- */

typedef struct {
    uint8_t node;
    const char *text;
    bool ok;
    char err[96];
    char out[VZ_CFG_TEXT_MAX];
} cfg_arg_t;

static void do_cfg(vz_bridge_t *b, void *arg)
{
    cfg_arg_t *a = (cfg_arg_t *)arg;
    vz_mod_t *v = vz_mod(b, a->node);
    if (!a->text) {
        a->ok = v != nullptr;
        if (!v) snprintf(a->err, sizeof a->err, "nincs ilyen modul");
        else if (v->has_cfg) vz_cfg_format(&v->cfg, a->out, sizeof a->out);
        else snprintf(a->out, sizeof a->out, "(nincs)");
        return;
    }
    a->ok = vz_set_config(b, a->node, a->text, a->err, sizeof a->err);
}

static CHIP_ERROR cmd_cfg(int argc, char **argv)
{
    if (argc < 1) {
        printf("cfg <node> [beállítás]   pl. cfg 5 cct:1-2@3000/6000 rgb:3-5\n"
               "  LED:      rgb:1-3 cct:5-6@2700/6500 cctc:… (állandó fény) mono:4 limit:mA trip:mA max:ch=mA fuse:b=mA\n"
               "  relé:     pair:1-2 max:1=35000 dead:500\n"
               "  bemeneti: btn:0 door:1 pir:2 switch:3 inv:1 deb:1=50 env:60\n");
        return CHIP_NO_ERROR;
    }
    static char text[200];
    cfg_arg_t a = {};
    a.node = (uint8_t)atoi(argv[0]);
    if (argc > 1) {
        join(argc, argv, 1, text, sizeof text);
        a.text = text;
    }
    if (!vzt_call(do_cfg, &a, 2000)) {
        printf("időtúllépés\n");
        return CHIP_NO_ERROR;
    }
    if (!a.ok) printf("HIBA: %s\n", a.err);
    else if (!a.text) printf("node %u: %s\n", a.node, a.out);
    else printf("rendben – leküldve, eltárolva\n");
    return CHIP_NO_ERROR;
}

/* ---- rules ---- */

typedef struct {
    const char *text;
    bool ok;
    char err[96];
} rules_arg_t;

static void do_rules(vz_bridge_t *b, void *arg)
{
    rules_arg_t *a = (rules_arg_t *)arg;
    a->ok = vz_set_rules(b, a->text, a->err, sizeof a->err);
}

static CHIP_ERROR cmd_rules(int argc, char **argv)
{
    nvs_handle_t h;
    static char text[256];
    if (argc == 0) {
        size_t l = sizeof text;
        text[0] = 0;
        if (nvs_open("vz_rules", NVS_READONLY, &h) == ESP_OK) {
            nvs_get_str(h, "rules", text, &l);
            nvs_close(h);
        }
        printf("szabályok: %s\n  alak: modul.bemenet:feltétel=művelet:modul.szám, pl. 3.0:short=toggle:5.1\n"
               "  feltétel: short double long on off · művelet: toggle on off · törlés: rules -\n",
               text[0] ? text : "(nincs)");
        return CHIP_NO_ERROR;
    }
    if (argc == 1 && !strcmp(argv[0], "-"))
        text[0] = 0;
    else
        join(argc, argv, 0, text, sizeof text);
    rules_arg_t a = {text, false, ""};
    vzt_call(do_rules, &a, 1000);
    if (!a.ok) {
        printf("HIBA: %s\n", a.err);
        return CHIP_NO_ERROR;
    }
    if (nvs_open("vz_rules", NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "rules", text);
        nvs_commit(h);
        nvs_close(h);
    }
    printf("rendben, eltárolva\n");
    return CHIP_NO_ERROR;
}

/* ---- forget ---- */

typedef struct {
    uint8_t node;
    uint32_t uid32;
} forget_arg_t;

static void do_forget(vz_bridge_t *b, void *arg)
{
    forget_arg_t *a = (forget_arg_t *)arg;
    const mp_module_t *m = mp_master_find(&b->master, a->node);
    a->uid32 = m ? m->uid32 : 0;
}

static CHIP_ERROR cmd_forget(int argc, char **argv)
{
    if (argc != 1) {
        printf("forget <node>\n");
        return CHIP_NO_ERROR;
    }
    forget_arg_t a = {(uint8_t)atoi(argv[0]), 0};
    vzt_call(do_forget, &a, 1000);
    if (!a.uid32) {
        printf("nincs ilyen modul\n");
        return CHIP_NO_ERROR;
    }
    vzt_cfg_erase(a.uid32);
    mb_forget(a.uid32);
    printf("a node %u (UID32 %08lx) endpointjai és beállítása törölve\n", a.node, (unsigned long)a.uid32);
    return CHIP_NO_ERROR;
}

/* ---- sim ---- */

static void do_sim_add(vz_bridge_t *b, void *arg) { *(int *)arg = vzt_sim_add_led(b, true); }
static void do_sim_print(vz_bridge_t *b, void *arg) { vzt_sim_print(); }

static CHIP_ERROR cmd_sim(int argc, char **argv)
{
    if (argc == 1 && !strcmp(argv[0], "led")) {
        int i = -1;
        vzt_call(do_sim_add, &i, 1000);
        if (i < 0) printf("nincs több hely (legfeljebb %d)\n", VZT_MAX_SIM);
        return CHIP_NO_ERROR;
    }
    if (argc == 1 && !strcmp(argv[0], "clear")) {
        for (int k = 0; k < VZT_MAX_SIM; k++) {
            uint32_t uid = vzt_sim_uid32(k);
            if (!uid) continue;
            vzt_cfg_erase(uid);
            mb_forget(uid);
        }
        vzt_sim_clear_nvs();
        printf("a virtuális modulok és endpointjaik törölve – újraindítás\n");
        fflush(stdout);
        vTaskDelay(pdMS_TO_TICKS(300));
        esp_restart();
    }
    if (argc == 1 && !strcmp(argv[0], "quiet")) vzt_sim_set_verbose(false);
    else if (argc == 1 && !strcmp(argv[0], "verbose")) vzt_sim_set_verbose(true);
    vzt_call(do_sim_print, nullptr, 1000);
    return CHIP_NO_ERROR;
}

/* ---- ha, diag, vbus ---- */

static CHIP_ERROR cmd_ha(int argc, char **argv)
{
    if (argc == 1 && (!strcmp(argv[0], "on") || !strcmp(argv[0], "off"))) {
        vzt_set_ha_online(!strcmp(argv[0], "on"));
        printf("HA kézzel: %s (a következő változásig – 5 s-onként a figyelő felülírhatja)\n", argv[0]);
    } else {
        printf("ha on|off\n");
    }
    return CHIP_NO_ERROR;
}

static CHIP_ERROR cmd_diag(int argc, char **argv)
{
    vh_can_status_t s;
    vh_can_get_status(&s);
    printf("VIN %.2f V · V_BUS %.2f V (%s) · eFuse %s\n", vh_vin_mv() / 1000.0, vh_vbus_mv() / 1000.0,
           vh_vbus_is_on() ? "BE" : "KI", vh_vbus_fault() ? "HIBA" : "rendben");
    printf("CAN %s, %s · TEC %u REC %u · adás %lu ok / %lu hiba · vétel %lu · eldobva %lu\n",
           vzt_can_ok() ? "fut" : "NEM fut", vh_can_state_name(s.state), s.tec, s.rec, (unsigned long)s.tx_ok,
           (unsigned long)s.tx_fail, (unsigned long)s.rx, (unsigned long)vzt_can_dropped());
    printf("RAM: szabad %lu B, legkevesebb %lu B, legnagyobb blokk %u B\n", (unsigned long)esp_get_free_heap_size(),
           (unsigned long)esp_get_minimum_free_heap_size(), (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
    return CHIP_NO_ERROR;
}

static CHIP_ERROR cmd_vbus(int argc, char **argv)
{
    if (argc == 1 && !strcmp(argv[0], "on")) vh_vbus_set(true);
    else if (argc == 1 && !strcmp(argv[0], "off")) vh_vbus_set(false);
    printf("V_BUS %s, %.2f V\n", vh_vbus_is_on() ? "BE" : "KI", vh_vbus_mv() / 1000.0);
    return CHIP_NO_ERROR;
}

static const chip::Shell::Command s_cmds[] = {
    {&cmd_list, "list", "modulok és Matter-endpointok"},
    {&cmd_cfg, "cfg", "cfg <node> [beállítás] – a modul beállítása"},
    {&cmd_rules, "rules", "rules [szabályok] – helyi szabályok (D132)"},
    {&cmd_forget, "forget", "forget <node> – a modul endpointjai és beállítása törlődik"},
    {&cmd_sim, "sim", "sim [led|clear|quiet|verbose] – virtuális LED-modul"},
    {&cmd_ha, "ha", "ha on|off – a HA-elérhetőség kézi felülírása"},
    {&cmd_diag, "diag", "VIN, V_BUS, eFuse, CAN, RAM"},
    {&cmd_vbus, "vbus", "vbus on|off – a lánc tápja"},
};

/* esp_console: argv[0] a parancs neve – a kezelők a CHIP shell szokása szerint nélküle kapják */
static int run_cmd(void *ctx, int argc, char **argv)
{
    const chip::Shell::Command *c = (const chip::Shell::Command *)ctx;
    return c->cmd_func(argc - 1, argv + 1) == CHIP_NO_ERROR ? 0 : 1;
}

void console_register(void)
{
    for (const auto &c : s_cmds) {
        esp_console_cmd_t cmd = {};
        cmd.command = c.cmd_name;
        cmd.help = c.cmd_help;
        cmd.func_w_context = run_cmd;
        cmd.context = (void *)&c;
        esp_console_cmd_register(&cmd);
    }
}
