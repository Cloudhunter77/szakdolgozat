/* Vezérlő – ADC: VIN_SENSE (GPIO0, ADC1_CH0), VBUS_SENSE (GPIO1, ADC1_CH1), kalibrálva (curve fitting) */
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "vh.h"

static const char *TAG = "vh_adc";
static adc_oneshot_unit_handle_t s_unit;
static adc_cali_handle_t s_cali[2]; /* VH_ATTEN_6DB, VH_ATTEN_12DB */
static int s_cur_atten[2] = {-1, -1};

static adc_atten_t to_atten(vh_atten_t a) { return a == VH_ATTEN_6DB ? ADC_ATTEN_DB_6 : ADC_ATTEN_DB_12; }

esp_err_t vh_adc_init(void)
{
    if (s_unit) return ESP_OK;
    adc_oneshot_unit_init_cfg_t ucfg = {.unit_id = ADC_UNIT_1, .ulp_mode = ADC_ULP_MODE_DISABLE};
    esp_err_t err = adc_oneshot_new_unit(&ucfg, &s_unit);
    if (err != ESP_OK) return err;
    for (int a = 0; a < 2; a++) {
        adc_cali_curve_fitting_config_t c = {
            .unit_id = ADC_UNIT_1,
            .chan = ADC_CHANNEL_0, /* a C6-on csatornánkénti kompenzáció van; a 0-s jó közelítés mindkettőre */
            .atten = to_atten((vh_atten_t)a),
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_curve_fitting(&c, &s_cali[a]) != ESP_OK) {
            ESP_LOGW(TAG, "nincs kalibráció (%s) – nyers becslés", a ? "12 dB" : "6 dB");
            s_cali[a] = NULL;
        }
    }
    return ESP_OK;
}

esp_err_t vh_adc_read(vh_adc_ch_t ch, vh_atten_t atten, int *pin_mv, int *raw)
{
    if (!s_unit) {
        esp_err_t e = vh_adc_init();
        if (e != ESP_OK) return e;
    }
    adc_channel_t c = ch == VH_ADC_VIN ? ADC_CHANNEL_0 : ADC_CHANNEL_1;
    if (s_cur_atten[ch] != (int)atten) {
        adc_oneshot_chan_cfg_t cc = {.atten = to_atten(atten), .bitwidth = ADC_BITWIDTH_DEFAULT};
        esp_err_t e = adc_oneshot_config_channel(s_unit, c, &cc);
        if (e != ESP_OK) return e;
        s_cur_atten[ch] = (int)atten;
    }
    int sum = 0;
    for (int i = 0; i < 16; i++) {
        int v = 0;
        esp_err_t e = adc_oneshot_read(s_unit, c, &v);
        if (e != ESP_OK) return e;
        sum += v;
    }
    int avg = sum / 16;
    if (raw) *raw = avg;
    if (pin_mv) {
        if (s_cali[atten] && adc_cali_raw_to_voltage(s_cali[atten], avg, pin_mv) == ESP_OK) {
            /* ok */
        } else {
            *pin_mv = avg * (atten == VH_ATTEN_6DB ? 1750 : 3300) / 4095; /* durva becslés */
        }
    }
    return ESP_OK;
}

static int scaled(vh_adc_ch_t ch, unsigned num, unsigned den)
{
    int mv = 0;
    if (vh_adc_read(ch, VH_ATTEN_12DB, &mv, NULL) != ESP_OK) return -1;
    return (int)((long)mv * (long)num / (long)den);
}

int vh_vin_mv(void) { return scaled(VH_ADC_VIN, VH_VIN_DIV_NUM, VH_VIN_DIV_DEN); }
int vh_vbus_mv(void) { return scaled(VH_ADC_VBUS, VH_VBUS_DIV_NUM, VH_VBUS_DIV_DEN); }
