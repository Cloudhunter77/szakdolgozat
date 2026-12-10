/*
 * Vezérlő – Matter-híd (D21): Aggregator + modulonként bridged endpointok, a beállítás szerint:
 *   LED-modul: lámpánként (csatornacsoport) egy – egyszínű → Dimmable Light, CCT → Color Temperature Light,
 *              RGB → Extended Color Light (HS + XY + CT);
 *   relémodul: relénként egy On/Off Plug-in Unit (F1; a redőny-endpoint F2);
 *   bemeneti:  nyomógomb → Generic Switch (rövid / hosszú / többszörös nyomás), kapcsoló → Generic Switch
 *              (latching), ajtó → Contact Sensor, mozgás → Occupancy Sensor.
 * Az endpoint ↔ (UID32, fajta, sorszám) hozzárendelés az NVS-ben („vz_ep”), így újraindulás után az endpointok
 * azonos számmal jönnek vissza (esp_matter_bridge resume), és újrapárosítás nélkül bővíthető.
 * A vezérlő saját RGB LED-je is egy lámpa (Extended Color Light, nem bridged): ha be van kapcsolva, a LED a
 * színét mutatja, különben az állapotot (app_main.cpp).
 */
#include <stdio.h>
#include <string.h>

#include <esp_log.h>
#include <esp_matter.h>
#include <esp_matter_bridge.h>
#include <math.h>
#include <nvs.h>

#include "mp_led.h"
#include "vz_color.h"

#include "mb.h"
#include "vzt.h"

using namespace esp_matter;
using namespace chip::app::Clusters;

static const char *TAG = "mb";

extern "C" void app_cmd_blink(void); /* app_main.cpp: visszajelzés az RGB LED-en */
extern "C" void app_onboard_light(bool on, uint8_t r, uint8_t g, uint8_t b); /* app_main.cpp: a saját LED mint lámpa */

enum : uint8_t { K_LIGHT = 1, K_RELAY = 2, K_BUTTON = 3, K_SWITCH = 4, K_CONTACT = 5, K_MOTION = 6 };

typedef struct {
    uint32_t uid32;
    uint8_t kind, index, sub; /* sub: a lámpa típusa (vz_light_type_t) */
    uint8_t node;
    uint16_t mired_min, mired_max; /* CCT */
    uint8_t ch, nch; /* lámpa: első csatorna (0–5) és a csatornák száma – a névhez; a régi (12 bájtos) rekordban nincs */
} ep_rec_t;
#define EP_REC_OLD_SIZE 12 /* a ch/nch előtti rekord: betöltéskor elfogadjuk, a modul beállítása pótolja */

typedef struct {
    bool used;
    uint16_t ep;
    ep_rec_t r;
    esp_matter_bridge::device_t *dev;
} ep_t;

#define MB_MAX_EP (MAX_BRIDGED_DEVICE_COUNT)
static ep_t s_ep[MB_MAX_EP];
static node_t *s_node;
static uint16_t s_aggr;
static bool s_started;
static uint16_t s_onboard = chip::kInvalidEndpointId; /* a vezérlő saját RGB LED-je */
static volatile bool s_internal; /* a saját attribútum-frissítésünk: ne menjen vissza a modulnak */

#define NS_EP "vz_ep"

static void ep_key(uint16_t ep, char k[8]) { snprintf(k, 8, "e%u", ep); }

static void rec_store(uint16_t ep, const ep_rec_t *r)
{
    nvs_handle_t h;
    char k[8];
    ep_key(ep, k);
    if (nvs_open(NS_EP, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_blob(h, k, r, sizeof *r);
        nvs_commit(h);
        nvs_close(h);
    }
}

static bool rec_load(uint16_t ep, ep_rec_t *r)
{
    nvs_handle_t h;
    char k[8];
    ep_key(ep, k);
    size_t l = sizeof *r;
    memset(r, 0, sizeof *r);
    if (nvs_open(NS_EP, NVS_READONLY, &h) != ESP_OK) return false;
    esp_err_t e = nvs_get_blob(h, k, r, &l);
    nvs_close(h);
    return e == ESP_OK && (l == sizeof *r || l == EP_REC_OLD_SIZE);
}

static void rec_erase(uint16_t ep)
{
    nvs_handle_t h;
    char k[8];
    ep_key(ep, k);
    if (nvs_open(NS_EP, NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, k);
        nvs_commit(h);
        nvs_close(h);
    }
}

static ep_t *find(uint32_t uid32, uint8_t kind, uint8_t index)
{
    for (auto &e : s_ep)
        if (e.used && e.r.uid32 == uid32 && e.r.kind == kind && e.r.index == index) return &e;
    return nullptr;
}

static ep_t *find_ep(uint16_t ep)
{
    for (auto &e : s_ep)
        if (e.used && e.ep == ep) return &e;
    return nullptr;
}

static ep_t *free_slot()
{
    for (auto &e : s_ep)
        if (!e.used) return &e;
    return nullptr;
}

/* ---- eszköztípusok ---- */

static uint32_t device_type_of(const ep_rec_t *r)
{
    switch (r->kind) {
    case K_LIGHT:
        return r->sub == VZ_LIGHT_RGB   ? endpoint::extended_color_light::get_device_type_id()
               : r->sub == VZ_LIGHT_CCT ? endpoint::color_temperature_light::get_device_type_id()
                                        : endpoint::dimmable_light::get_device_type_id();
    case K_RELAY: return endpoint::on_off_plug_in_unit::get_device_type_id();
    case K_BUTTON:
    case K_SWITCH: return endpoint::generic_switch::get_device_type_id();
    case K_CONTACT: return endpoint::contact_sensor::get_device_type_id();
    case K_MOTION: return endpoint::occupancy_sensor::get_device_type_id();
    default: return 0;
    }
}

static void light_common(endpoint::dimmable_light::config_t &c)
{
    c.on_off.on_off = false;
    c.on_off_lighting.start_up_on_off = nullptr; /* áramszünet után a legutóbbi */
    c.level_control.current_level = 254;
    c.level_control.on_level = nullptr;
    c.level_control_lighting.start_up_current_level = nullptr;
}

static esp_err_t device_type_cb(endpoint_t *ep, uint32_t device_type_id, void *priv)
{
    const ep_rec_t *r = (const ep_rec_t *)priv;
    if (!r) return ESP_ERR_INVALID_ARG;
    if (device_type_id == endpoint::dimmable_light::get_device_type_id()) {
        endpoint::dimmable_light::config_t c;
        light_common(c);
        return endpoint::dimmable_light::add(ep, &c);
    }
    if (device_type_id == endpoint::color_temperature_light::get_device_type_id()) {
        endpoint::color_temperature_light::config_t c;
        light_common(c);
        c.color_control.color_mode = (uint8_t)ColorControl::ColorMode::kColorTemperature;
        c.color_control.enhanced_color_mode = (uint8_t)ColorControl::ColorMode::kColorTemperature;
        c.color_control_color_temperature.color_temp_physical_min_mireds = r->mired_min;
        c.color_control_color_temperature.color_temp_physical_max_mireds = r->mired_max;
        c.color_control_color_temperature.couple_color_temp_to_level_min_mireds = r->mired_min;
        c.color_control_color_temperature.color_temperature_mireds = (uint16_t)((r->mired_min + r->mired_max) / 2);
        c.color_control_color_temperature.start_up_color_temperature_mireds = nullptr;
        return endpoint::color_temperature_light::add(ep, &c);
    }
    if (device_type_id == endpoint::extended_color_light::get_device_type_id()) {
        endpoint::extended_color_light::config_t c;
        light_common(c);
        c.color_control.color_mode = (uint8_t)ColorControl::ColorMode::kCurrentHueAndCurrentSaturation;
        c.color_control.enhanced_color_mode = (uint8_t)ColorControl::ColorMode::kCurrentHueAndCurrentSaturation;
        c.color_control_color_temperature.color_temp_physical_min_mireds = 153; /* 6500 K */
        c.color_control_color_temperature.color_temp_physical_max_mireds = 500; /* 2000 K */
        c.color_control_color_temperature.couple_color_temp_to_level_min_mireds = 153;
        c.color_control_color_temperature.start_up_color_temperature_mireds = nullptr;
        esp_err_t e = endpoint::extended_color_light::add(ep, &c);
        if (e != ESP_OK) return e;
        cluster_t *cc = cluster::get(ep, ColorControl::Id);
        cluster::color_control::feature::hue_saturation::config_t hs;
        cluster::color_control::feature::hue_saturation::add(cc, &hs);
        cluster::color_control::feature::enhanced_hue::config_t eh;
        cluster::color_control::feature::enhanced_hue::add(cc, &eh);
        return ESP_OK;
    }
    if (device_type_id == endpoint::on_off_plug_in_unit::get_device_type_id()) {
        endpoint::on_off_plug_in_unit::config_t c;
        c.on_off.on_off = false;
        c.on_off_lighting.start_up_on_off = nullptr;
        return endpoint::on_off_plug_in_unit::add(ep, &c);
    }
    if (device_type_id == endpoint::generic_switch::get_device_type_id()) {
        endpoint::generic_switch::config_t c;
        namespace f = cluster::switch_cluster::feature;
        if (r->kind == K_SWITCH) {
            c.switch_cluster.feature_flags = f::latching_switch::get_id();
        } else {
            c.switch_cluster.feature_flags = f::momentary_switch::get_id() | f::momentary_switch_release::get_id() |
                                             f::momentary_switch_long_press::get_id() |
                                             f::momentary_switch_multi_press::get_id();
            c.switch_cluster.features.momentary_switch_multi_press.multi_press_max = 3;
        }
        return endpoint::generic_switch::add(ep, &c);
    }
    if (device_type_id == endpoint::contact_sensor::get_device_type_id()) {
        endpoint::contact_sensor::config_t c;
        return endpoint::contact_sensor::add(ep, &c);
    }
    if (device_type_id == endpoint::occupancy_sensor::get_device_type_id()) {
        endpoint::occupancy_sensor::config_t c;
        c.occupancy_sensing.occupancy_sensor_type = 0; /* PIR */
        c.occupancy_sensing.occupancy_sensor_type_bitmap = 1;
        c.occupancy_sensing.feature_flags = cluster::occupancy_sensing::feature::passive_infrared::get_id();
        return endpoint::occupancy_sensor::add(ep, &c);
    }
    ESP_LOGE(TAG, "ismeretlen eszköztípus 0x%04lx", (unsigned long)device_type_id);
    return ESP_ERR_NOT_SUPPORTED;
}

static const char *kind_name(uint8_t k)
{
    switch (k) {
    case K_LIGHT: return "lámpa";
    case K_RELAY: return "relé";
    case K_BUTTON: return "gomb";
    case K_SWITCH: return "kapcsoló";
    case K_CONTACT: return "ajtó";
    case K_MOTION: return "mozgás";
    default: return "?";
    }
}

static const char *light_type_name(uint8_t t)
{
    switch (t) {
    case VZ_LIGHT_MONO: return "mono";
    case VZ_LIGHT_CCT: return "CCT";
    case VZ_LIGHT_RGB: return "RGB";
    default: return "lámpa";
    }
}

/* A HA-ban látszó név a modul kimenete szerint: »LED CH3-4 CCT (node 3)«, »relé K3 (node 4)«, »ajtó IN1 (node 5)« */
static void make_label(const ep_rec_t *r, char *label, size_t len)
{
    if (r->kind == K_LIGHT && r->nch == 1)
        snprintf(label, len, "LED CH%u %s (node %u)", r->ch + 1, light_type_name(r->sub), r->node);
    else if (r->kind == K_LIGHT && r->nch > 1)
        snprintf(label, len, "LED CH%u-%u %s (node %u)", r->ch + 1, r->ch + r->nch, light_type_name(r->sub), r->node);
    else if (r->kind == K_RELAY)
        snprintf(label, len, "relé K%u (node %u)", r->index + 1, r->node);
    else if (r->kind != K_LIGHT)
        snprintf(label, len, "%s IN%u (node %u)", kind_name(r->kind), r->index, r->node);
    else /* régi rekord, a modul még nem jelentkezett */
        snprintf(label, len, "%s %u/%u", kind_name(r->kind), r->node, r->index + 1);
}

/* A BridgedDeviceBasicInformation: név és egyedi azonosító (a HA ebből nevez el) */
static void set_labels(ep_t *e)
{
    char label[33], uid[32];
    make_label(&e->r, label, sizeof label);
    snprintf(uid, sizeof uid, "%08lx-%u-%u", (unsigned long)e->r.uid32, e->r.kind, e->r.index);
    cluster_t *c = cluster::get(e->dev->endpoint, BridgedDeviceBasicInformation::Id);
    if (!c) return;
    namespace a = cluster::bridged_device_basic_information::attribute;
    if (!attribute::get(c, BridgedDeviceBasicInformation::Attributes::NodeLabel::Id))
        a::create_node_label(c, label, (uint16_t)strlen(label));
    else {
        esp_matter_attr_val_t v = esp_matter_char_str(label, (uint16_t)strlen(label));
        attribute::update(e->ep, BridgedDeviceBasicInformation::Id, BridgedDeviceBasicInformation::Attributes::NodeLabel::Id, &v);
    }
    if (!attribute::get(c, BridgedDeviceBasicInformation::Attributes::UniqueID::Id))
        a::create_unique_id(c, uid, (uint16_t)strlen(uid));
    if (!attribute::get(c, BridgedDeviceBasicInformation::Attributes::VendorName::Id)) {
        static char vendor[] = "BME szakdolgozat";
        a::create_vendor_name(c, vendor, (uint16_t)strlen(vendor));
    }
}

static ep_t *create_ep(const ep_rec_t *r)
{
    ep_t *e = free_slot();
    if (!e) {
        ESP_LOGE(TAG, "elfogytak az endpointok (%d)", (int)MB_MAX_EP);
        return nullptr;
    }
    e->r = *r;
    e->dev = esp_matter_bridge::create_device(s_node, s_aggr, device_type_of(r), &e->r);
    if (!e->dev) return nullptr;
    e->ep = endpoint::get_id(e->dev->endpoint);
    e->used = true;
    rec_store(e->ep, &e->r);
    set_labels(e);
    if (s_started) endpoint::enable(e->dev->endpoint);
    ESP_LOGI(TAG, "endpoint %u: %s %u/%u (UID32 %08lx)", e->ep, kind_name(r->kind), r->node, r->index + 1,
             (unsigned long)r->uid32);
    return e;
}

static void remove_ep(ep_t *e)
{
    ESP_LOGI(TAG, "endpoint %u törölve (%s %u/%u)", e->ep, kind_name(e->r.kind), e->r.node, e->r.index + 1);
    rec_erase(e->ep);
    esp_matter_bridge::remove_device(e->dev);
    e->used = false;
    e->dev = nullptr;
}

/* ---- attribútumok olvasása ---- */

static bool get_val(uint16_t ep, uint32_t cl, uint32_t at, esp_matter_attr_val_t *v)
{
    if (!cluster::get(ep, cl)) return false; /* pl. az egyszínű lámpán nincs ColorControl – ne logoljon hibát */
    attribute_t *a = attribute::get(ep, cl, at);
    return a && attribute::get_val(a, v) == ESP_OK;
}

static void read_light(uint16_t ep, vz_light_state_t *s)
{
    esp_matter_attr_val_t v;
    memset(s, 0, sizeof *s);
    s->level = 254;
    if (get_val(ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &v)) s->on = v.val.b;
    if (get_val(ep, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id, &v) && v.val.u8)
        s->level = v.val.u8;
    if (get_val(ep, ColorControl::Id, ColorControl::Attributes::ColorMode::Id, &v))
        s->mode = v.val.u8 == (uint8_t)ColorControl::ColorMode::kColorTemperature ? VZ_COLOR_CT
                  : v.val.u8 == (uint8_t)ColorControl::ColorMode::kCurrentXAndCurrentY ? VZ_COLOR_XY
                                                                                       : VZ_COLOR_HS;
    if (get_val(ep, ColorControl::Id, ColorControl::Attributes::ColorTemperatureMireds::Id, &v)) s->mireds = v.val.u16;
    /* Az EnhancedCurrentHue csak az Enhanced… parancsoknál érvényes (EnhancedColorMode = 3); a sima MoveToHue…
     * (pl. a HA színválasztója) csak a CurrentHue-t írja – a 16 bites érték ilyenkor régi. */
    bool enhanced = get_val(ep, ColorControl::Id, ColorControl::Attributes::EnhancedColorMode::Id, &v) &&
                    v.val.u8 == (uint8_t)ColorControl::EnhancedColorMode::kEnhancedCurrentHueAndCurrentSaturation;
    if (enhanced && get_val(ep, ColorControl::Id, ColorControl::Attributes::EnhancedCurrentHue::Id, &v))
        s->hue = v.val.u16;
    else if (get_val(ep, ColorControl::Id, ColorControl::Attributes::CurrentHue::Id, &v))
        s->hue = (uint16_t)(v.val.u8 * 256u);
    if (get_val(ep, ColorControl::Id, ColorControl::Attributes::CurrentSaturation::Id, &v)) s->sat = v.val.u8;
    if (get_val(ep, ColorControl::Id, ColorControl::Attributes::CurrentX::Id, &v)) s->x = v.val.u16;
    if (get_val(ep, ColorControl::Id, ColorControl::Attributes::CurrentY::Id, &v)) s->y = v.val.u16;
}

/* ---- Matter → modul ---- */

/* PRE_UPDATE: a lámpa állapota a régi értékekből és az épp változóból; false, ha az attribútum nem érinti */
static bool light_state_update(uint16_t ep_id, uint32_t cl, uint32_t at, const esp_matter_attr_val_t *val,
                               vz_light_state_t *out)
{
    if (cl != OnOff::Id && cl != LevelControl::Id && cl != ColorControl::Id) return false;
    vz_light_state_t s;
    read_light(ep_id, &s); /* PRE_UPDATE: a régi értékek… */
    if (cl == OnOff::Id && at == OnOff::Attributes::OnOff::Id) s.on = val->val.b; /* …és az új */
    else if (cl == LevelControl::Id && at == LevelControl::Attributes::CurrentLevel::Id) {
        if (val->val.u8) s.level = val->val.u8;
    } else if (cl == ColorControl::Id) {
        switch (at) {
        case ColorControl::Attributes::ColorTemperatureMireds::Id: s.mireds = val->val.u16; s.mode = VZ_COLOR_CT; break;
        case ColorControl::Attributes::EnhancedCurrentHue::Id: s.hue = val->val.u16; s.mode = VZ_COLOR_HS; break;
        case ColorControl::Attributes::CurrentHue::Id: s.hue = (uint16_t)(val->val.u8 * 256u); s.mode = VZ_COLOR_HS; break;
        case ColorControl::Attributes::CurrentSaturation::Id: s.sat = val->val.u8; s.mode = VZ_COLOR_HS; break;
        case ColorControl::Attributes::CurrentX::Id: s.x = val->val.u16; s.mode = VZ_COLOR_XY; break;
        case ColorControl::Attributes::CurrentY::Id: s.y = val->val.u16; s.mode = VZ_COLOR_XY; break;
        case ColorControl::Attributes::ColorMode::Id:
            s.mode = val->val.u8 == (uint8_t)ColorControl::ColorMode::kColorTemperature ? VZ_COLOR_CT
                     : val->val.u8 == (uint8_t)ColorControl::ColorMode::kCurrentXAndCurrentY ? VZ_COLOR_XY
                                                                                           : VZ_COLOR_HS;
            break;
        default: return false;
        }
    } else {
        return false;
    }
    *out = s;
    return true;
}

/* A saját LED: ugyanaz a keverés, mint egy RGB-szalagnál; a WS2812 kitöltése a lineáris fénnyel arányos */
static void onboard_apply(const vz_light_state_t *s)
{
    static const vz_group_t g = {VZ_LIGHT_RGB, 0, 0, 0, false};
    uint16_t p[3] = {0, 0, 0};
    uint8_t c[3] = {0, 0, 0};
    if (s->on) {
        vz_mix(&g, s, p);
        for (int i = 0; i < 3; i++) c[i] = (uint8_t)lroundf(255.0f * mp_led_p_to_light(p[i] / 65535.0f));
    }
    app_onboard_light(s->on, c[0], c[1], c[2]);
}

extern "C" esp_err_t mb_attribute_update(uint16_t ep_id, uint32_t cl, uint32_t at, esp_matter_attr_val_t *val)
{
    if (s_internal) return ESP_OK;
    vz_light_state_t s;
    if (ep_id == s_onboard) {
        if (light_state_update(ep_id, cl, at, val, &s)) onboard_apply(&s);
        return ESP_OK;
    }
    ep_t *e = find_ep(ep_id);
    if (!e) return ESP_OK;
    if (e->r.kind == K_LIGHT && light_state_update(ep_id, cl, at, val, &s)) {
        /* A Matter-szerver maga lépteti az átmeneteket (sok kis frissítés): a modul 0,2 s-os simítással követi */
        vzt_light(e->r.uid32, e->r.index, &s, 2);
        app_cmd_blink();
    } else if (e->r.kind == K_RELAY && cl == OnOff::Id && at == OnOff::Attributes::OnOff::Id) {
        vzt_relay(e->r.uid32, e->r.index, val->val.b);
        app_cmd_blink();
    }
    return ESP_OK;
}

/* ---- modul → Matter (a vzt-feladatból) ---- */

extern "C" void mb_on_configured(uint32_t uid32, uint8_t node, const vz_cfg_t *cfg)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    bool want[8][8] = {}; /* [kind][index] */
    auto ensure = [&](ep_rec_t r) {
        want[r.kind][r.index] = true;
        ep_t *e = find(uid32, r.kind, r.index);
        if (e && (e->r.sub != r.sub || e->r.mired_min != r.mired_min || e->r.mired_max != r.mired_max)) {
            remove_ep(e); /* a típus vagy a tartomány változott */
            e = nullptr;
        }
        if (!e) {
            create_ep(&r);
        } else if (e->r.node != node || e->r.ch != r.ch || e->r.nch != r.nch) {
            e->r.node = node;
            e->r.ch = r.ch;
            e->r.nch = r.nch;
            rec_store(e->ep, &e->r);
            set_labels(e);
        }
    };
    if (cfg->hw_type == MP_HW_TYPE_LED) {
        for (uint8_t g = 0; g < cfg->u.led.ngroups; g++) {
            const vz_group_t &gr = cfg->u.led.groups[g];
            ep_rec_t r = {uid32, K_LIGHT, g, gr.type, node, 0, 0, gr.first,
                          (uint8_t)(gr.type == VZ_LIGHT_RGB ? 3 : gr.type == VZ_LIGHT_CCT ? 2 : 1)};
            if (gr.type == VZ_LIGHT_CCT) {
                r.mired_min = (uint16_t)(1000000u / (gr.kelvin_cold ? gr.kelvin_cold : 6500u));
                r.mired_max = (uint16_t)(1000000u / (gr.kelvin_warm ? gr.kelvin_warm : 2700u));
            }
            ensure(r);
        }
    } else if (cfg->hw_type == MP_HW_TYPE_RELAY_24V || cfg->hw_type == MP_HW_TYPE_RELAY_12V) {
        for (uint8_t k = 0; k < MP_RELAY_COUNT; k++) ensure(ep_rec_t{uid32, K_RELAY, k, 0, node, 0, 0});
    } else if (cfg->hw_type == MP_HW_TYPE_INPUT) {
        for (uint8_t i = 0; i < MP_INPUT_COUNT; i++) {
            uint8_t k = 0;
            switch (cfg->u.input.type[i]) {
            case VZ_IN_BUTTON: k = K_BUTTON; break;
            case VZ_IN_SWITCH: k = K_SWITCH; break;
            case VZ_IN_CONTACT: k = K_CONTACT; break;
            case VZ_IN_MOTION: k = K_MOTION; break;
            default: break;
            }
            if (k) ensure(ep_rec_t{uid32, k, i, 0, node, 0, 0});
        }
    }
    /* ami már nincs a beállításban: törölni */
    for (auto &e : s_ep)
        if (e.used && e.r.uid32 == uid32 && !want[e.r.kind][e.r.index]) remove_ep(&e);
    mb_on_reachable_locked(uid32, true);
}

extern "C" void mb_on_reachable_locked(uint32_t uid32, bool reachable)
{
    esp_matter_attr_val_t v = esp_matter_bool(reachable);
    for (auto &e : s_ep)
        if (e.used && e.r.uid32 == uid32)
            attribute::update(e.ep, BridgedDeviceBasicInformation::Id,
                              BridgedDeviceBasicInformation::Attributes::Reachable::Id, &v);
}

extern "C" void mb_on_reachable(uint32_t uid32, bool reachable)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    mb_on_reachable_locked(uid32, reachable);
}

extern "C" void mb_on_local(uint32_t uid32, uint8_t hw_type, uint8_t index, bool on)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    ep_t *e = find(uid32, hw_type == MP_HW_TYPE_LED ? K_LIGHT : K_RELAY, index);
    if (!e) return;
    esp_matter_attr_val_t v = esp_matter_bool(on);
    s_internal = true;
    attribute::update(e->ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &v);
    s_internal = false;
}

extern "C" void mb_on_gesture(uint32_t uid32, uint8_t input, vz_gesture_t g, uint8_t count)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    ep_t *e = nullptr;
    for (uint8_t k : {K_BUTTON, K_SWITCH, K_CONTACT, K_MOTION})
        if ((e = find(uid32, k, input))) break;
    if (!e) return;
    namespace ev = cluster::switch_cluster::event;
    auto pos = [&](uint8_t p) {
        esp_matter_attr_val_t v = esp_matter_uint8(p);
        attribute::update(e->ep, Switch::Id, Switch::Attributes::CurrentPosition::Id, &v);
    };
    switch (e->r.kind) {
    case K_BUTTON:
        switch (g) {
        case VZ_G_PRESS: pos(1); ev::send_initial_press(e->ep, 1); break;
        case VZ_G_LONG_PRESS: ev::send_long_press(e->ep, 1); break;
        case VZ_G_SHORT_RELEASE: pos(0); ev::send_short_release(e->ep, 1); break;
        case VZ_G_LONG_RELEASE: pos(0); ev::send_long_release(e->ep, 1); break;
        case VZ_G_MULTI_COMPLETE: ev::send_multi_press_complete(e->ep, 1, count); break;
        default: break;
        }
        break;
    case K_SWITCH:
        if (g == VZ_G_ON || g == VZ_G_OFF) {
            pos(g == VZ_G_ON ? 1 : 0);
            ev::send_switch_latched(e->ep, g == VZ_G_ON ? 1 : 0);
        }
        break;
    case K_CONTACT:
        if (g == VZ_G_ON || g == VZ_G_OFF) {
            esp_matter_attr_val_t v = esp_matter_bool(g == VZ_G_ON); /* aktív = csukva (érintkezés) */
            attribute::update(e->ep, BooleanState::Id, BooleanState::Attributes::StateValue::Id, &v);
        }
        break;
    case K_MOTION:
        if (g == VZ_G_ON || g == VZ_G_OFF) {
            esp_matter_attr_val_t v = esp_matter_bitmap8(g == VZ_G_ON ? 1 : 0);
            attribute::update(e->ep, OccupancySensing::Id, OccupancySensing::Attributes::Occupancy::Id, &v);
        }
        break;
    default: break;
    }
}

extern "C" bool mb_get_light(uint32_t uid32, uint8_t group, vz_light_state_t *s)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    ep_t *e = find(uid32, K_LIGHT, group);
    if (!e) return false;
    read_light(e->ep, s);
    return true;
}

extern "C" bool mb_get_relay(uint32_t uid32, uint8_t k, bool *on)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    ep_t *e = find(uid32, K_RELAY, k);
    esp_matter_attr_val_t v;
    if (!e || !get_val(e->ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &v)) return false;
    *on = v.val.b;
    return true;
}

/* ---- indítás ---- */

esp_err_t mb_init(node_t *node)
{
    s_node = node;
    endpoint::aggregator::config_t ac;
    endpoint_t *aggr = endpoint::aggregator::create(node, &ac, ENDPOINT_FLAG_NONE, nullptr);
    if (!aggr) return ESP_FAIL;
    s_aggr = endpoint::get_id(aggr);

    /* a saját RGB LED: a dinamikus (bridged) endpointok előtt, fix számmal */
    endpoint::extended_color_light::config_t c;
    light_common(c);
    c.color_control.color_mode = (uint8_t)ColorControl::ColorMode::kCurrentHueAndCurrentSaturation;
    c.color_control.enhanced_color_mode = (uint8_t)ColorControl::ColorMode::kCurrentHueAndCurrentSaturation;
    c.color_control_color_temperature.color_temp_physical_min_mireds = 153; /* 6500 K */
    c.color_control_color_temperature.color_temp_physical_max_mireds = 500; /* 2000 K */
    c.color_control_color_temperature.couple_color_temp_to_level_min_mireds = 153;
    c.color_control_color_temperature.start_up_color_temperature_mireds = nullptr;
    endpoint_t *led = endpoint::extended_color_light::create(node, &c, ENDPOINT_FLAG_NONE, nullptr);
    if (led) {
        cluster_t *cc = cluster::get(led, ColorControl::Id);
        cluster::color_control::feature::hue_saturation::config_t hs;
        cluster::color_control::feature::hue_saturation::add(cc, &hs);
        cluster::color_control::feature::enhanced_hue::config_t eh;
        cluster::color_control::feature::enhanced_hue::add(cc, &eh);
        s_onboard = endpoint::get_id(led);
        ESP_LOGI(TAG, "endpoint %u: a vezérlő RGB LED-je", s_onboard);
    }
    return esp_matter_bridge::initialize(node, device_type_cb);
}

/* A tárolt endpointok visszaállítása (ugyanazzal a számmal) – csak az esp_matter::start után: a resume a
 * „legkisebb szabad endpoint-szám” alá enged, és ezt a start olvassa be az NVS-ből. */
static void resume_all()
{
    uint16_t ids[MAX_BRIDGED_DEVICE_COUNT];
    if (esp_matter_bridge::get_bridged_endpoint_ids(ids) != ESP_OK) return;
    for (size_t i = 0; i < MAX_BRIDGED_DEVICE_COUNT; i++) {
        if (ids[i] == chip::kInvalidEndpointId) continue;
        ep_t *e = free_slot();
        ep_rec_t r;
        if (!e || !rec_load(ids[i], &r) || find(r.uid32, r.kind, r.index)) {
            ESP_LOGW(TAG, "endpoint %u: nincs (egyedi) hozzárendelés – törlöm", ids[i]);
            esp_matter_bridge::erase_bridged_device_info(ids[i]);
            rec_erase(ids[i]);
            continue;
        }
        e->r = r;
        e->dev = esp_matter_bridge::resume_device(s_node, ids[i], &e->r); /* hiba: a híd-adatot maga törli */
        if (!e->dev) {
            rec_erase(ids[i]);
            continue;
        }
        e->ep = ids[i];
        e->used = true;
        set_labels(e);
        /* amíg a modul nem jelentkezik: nem elérhető */
        esp_matter_attr_val_t v = esp_matter_bool(false);
        attribute::set_val(attribute::get(e->ep, BridgedDeviceBasicInformation::Id,
                                          BridgedDeviceBasicInformation::Attributes::Reachable::Id),
                           &v);
        endpoint::enable(e->dev->endpoint);
        ESP_LOGI(TAG, "endpoint %u visszaállítva: %s %u/%u", e->ep, kind_name(r.kind), r.node, r.index + 1);
    }
}

extern "C" void mb_started(void)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    resume_all();
    s_started = true;
    if (s_onboard != chip::kInvalidEndpointId) { /* a legutóbbi állapot (az attribútumok az NVS-ben) */
        vz_light_state_t s;
        read_light(s_onboard, &s);
        onboard_apply(&s);
    }
}


extern "C" void mb_list(void)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    printf("Matter-endpointok (aggregator: %u):\n", s_aggr);
    if (s_onboard != chip::kInvalidEndpointId) {
        esp_matter_attr_val_t v;
        printf("  ep %-3u a vezérlő RGB LED-je", s_onboard);
        if (get_val(s_onboard, OnOff::Id, OnOff::Attributes::OnOff::Id, &v)) printf("  %s", v.val.b ? "BE" : "KI");
        if (get_val(s_onboard, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id, &v))
            printf("  szint %u", v.val.u8);
        printf("\n");
    }
    int n = 0;
    for (auto &e : s_ep) {
        if (!e.used) continue;
        esp_matter_attr_val_t v;
        bool reach = get_val(e.ep, BridgedDeviceBasicInformation::Id,
                             BridgedDeviceBasicInformation::Attributes::Reachable::Id, &v) && v.val.b;
        printf("  ep %-3u %-8s node %-3u #%u  UID32 %08lx  %s", e.ep, kind_name(e.r.kind), e.r.node, e.r.index + 1,
               (unsigned long)e.r.uid32, reach ? "elérhető" : "NEM elérhető");
        if (e.r.kind == K_LIGHT || e.r.kind == K_RELAY) {
            if (get_val(e.ep, OnOff::Id, OnOff::Attributes::OnOff::Id, &v)) printf("  %s", v.val.b ? "BE" : "KI");
            if (get_val(e.ep, LevelControl::Id, LevelControl::Attributes::CurrentLevel::Id, &v))
                printf("  szint %u", v.val.u8);
        }
        printf("\n");
        n++;
    }
    if (!n) printf("  (nincs)\n");
}

extern "C" void mb_forget(uint32_t uid32)
{
    lock::ScopedChipStackLock lk(portMAX_DELAY);
    for (auto &e : s_ep)
        if (e.used && e.r.uid32 == uid32) remove_ep(&e);
}
