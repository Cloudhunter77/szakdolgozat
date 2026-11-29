/*
 * Vezérlő – CAN (TWAI0, GPIO18 TX / GPIO19 RX) az ESP-IDF 5.5 új TWAI-meghajtójával (esp_twai_onchip).
 *   NORMAL   – rendes résztvevő (nyugtáz);
 *   SELFTEST – nyugta nélkül ad, és a saját keretét a buszról (a transceiveren át) visszaolvassa: a GPIO-k, a
 *              TCAN1044AV és a tápja (JP2/JP3) ellenőrzése más node nélkül;
 *   LISTEN   – csak hallgat (nem nyugtáz, nem ad).
 * A vett keretek egy FreeRTOS-sorba kerülnek (mp_frame_t). Az adás mutatót ad át a meghajtónak, ezért a keretek
 * egy körpufferben élnek, amíg ki nem mentek.
 */
#include <string.h>

#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "vh.h"

#define RXQ_LEN 64
#define TX_DEPTH 8
#define TX_SLOTS 16 /* > TX_DEPTH + 1 (egy a hardverben) */

typedef struct {
    twai_frame_t f;
    uint8_t data[8];
} tx_slot_t;

static twai_node_handle_t s_node;
static QueueHandle_t s_rxq;
static tx_slot_t s_tx[TX_SLOTS];
static unsigned s_tx_next;
static volatile vh_can_status_t s_st;

static bool IRAM_ATTR on_rx(twai_node_handle_t h, const twai_rx_done_event_data_t *ed, void *ctx)
{
    (void)ed;
    (void)ctx;
    uint8_t buf[8];
    twai_frame_t rx = {.buffer = buf, .buffer_len = sizeof buf};
    if (twai_node_receive_from_isr(h, &rx) != ESP_OK) return false;
    mp_frame_t m = {
        .id = rx.header.id,
        .ext = rx.header.ide,
        .len = (uint8_t)(rx.header.dlc > 8 ? 8 : rx.header.dlc),
    };
    memcpy(m.data, buf, m.len);
    BaseType_t woken = pdFALSE;
    if (xQueueSendFromISR(s_rxq, &m, &woken) == pdTRUE)
        s_st.rx++;
    else
        s_st.rx_dropped++;
    return woken == pdTRUE;
}

static bool IRAM_ATTR on_tx(twai_node_handle_t h, const twai_tx_done_event_data_t *ed, void *ctx)
{
    (void)h;
    (void)ctx;
    if (ed->is_tx_success)
        s_st.tx_ok++;
    else
        s_st.tx_fail++;
    return false;
}

static bool IRAM_ATTR on_err(twai_node_handle_t h, const twai_error_event_data_t *ed, void *ctx)
{
    (void)h;
    (void)ctx;
    s_st.bus_errors++;
    if (ed->err_flags.bit_err) s_st.err_bit++;
    if (ed->err_flags.stuff_err) s_st.err_stuff++;
    if (ed->err_flags.form_err) s_st.err_form++;
    if (ed->err_flags.ack_err) s_st.err_ack++;
    if (ed->err_flags.arb_lost) s_st.err_arb++;
    return false;
}

static bool IRAM_ATTR on_state(twai_node_handle_t h, const twai_state_change_event_data_t *ed, void *ctx)
{
    (void)h;
    (void)ctx;
    s_st.state = (uint8_t)ed->new_sta;
    return false;
}

esp_err_t vh_can_start(vh_can_mode_t mode, uint32_t bitrate)
{
    vh_can_stop();
    if (!s_rxq) s_rxq = xQueueCreate(RXQ_LEN, sizeof(mp_frame_t));
    if (!s_rxq) return ESP_ERR_NO_MEM;
    xQueueReset(s_rxq);
    memset((void *)&s_st, 0, sizeof s_st);

    twai_onchip_node_config_t c = {
        .io_cfg = {.tx = VH_PIN_CAN_TX, .rx = VH_PIN_CAN_RX, .quanta_clk_out = -1, .bus_off_indicator = -1},
        .bit_timing = {.bitrate = bitrate},
        .fail_retry_cnt = mode == VH_CAN_SELFTEST ? 0 : 3, /* ne ragadjon be egy nyugtázatlan keret */
        .tx_queue_depth = TX_DEPTH,
        .flags = {
            .enable_self_test = mode == VH_CAN_SELFTEST,
            .enable_loopback = mode == VH_CAN_SELFTEST,
            .enable_listen_only = mode == VH_CAN_LISTEN,
        },
    };
    esp_err_t e = twai_new_node_onchip(&c, &s_node);
    if (e != ESP_OK) return e;
    twai_event_callbacks_t cbs = {.on_rx_done = on_rx, .on_tx_done = on_tx, .on_error = on_err, .on_state_change = on_state};
    e = twai_node_register_event_callbacks(s_node, &cbs, NULL);
    if (e == ESP_OK) e = twai_node_enable(s_node);
    if (e != ESP_OK) {
        twai_node_delete(s_node);
        s_node = NULL;
        return e;
    }
    s_st.running = true;
    s_st.mode = mode;
    s_st.bitrate = bitrate;
    return ESP_OK;
}

void vh_can_stop(void)
{
    if (!s_node) return;
    twai_node_transmit_wait_all_done(s_node, 100);
    twai_node_disable(s_node);
    twai_node_delete(s_node);
    s_node = NULL;
    s_st.running = false;
}

esp_err_t vh_can_send(const mp_frame_t *f, int timeout_ms)
{
    if (!s_node) return ESP_ERR_INVALID_STATE;
    if (f->len > 8) return ESP_ERR_INVALID_ARG;
    tx_slot_t *s = &s_tx[s_tx_next++ % TX_SLOTS];
    memset(s, 0, sizeof *s);
    memcpy(s->data, f->data, f->len);
    s->f.header.id = f->id;
    s->f.header.ide = f->ext ? 1 : 0;
    s->f.header.dlc = f->len;
    s->f.buffer = s->data;
    s->f.buffer_len = f->len;
    return twai_node_transmit(s_node, &s->f, timeout_ms);
}

bool vh_can_recv(mp_frame_t *f, int timeout_ms)
{
    if (!s_rxq) return false;
    return xQueueReceive(s_rxq, f, timeout_ms < 0 ? portMAX_DELAY : pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void vh_can_get_status(vh_can_status_t *st)
{
    memcpy(st, (const void *)&s_st, sizeof *st);
    if (s_node) {
        twai_node_status_t ns;
        twai_node_record_t rec;
        if (twai_node_get_info(s_node, &ns, &rec) == ESP_OK) {
            st->state = (uint8_t)ns.state;
            st->tec = ns.tx_error_count;
            st->rec = ns.rx_error_count;
            st->bus_errors = rec.bus_err_num;
        }
    }
}

esp_err_t vh_can_recover(void) { return s_node ? twai_node_recover(s_node) : ESP_ERR_INVALID_STATE; }

const char *vh_can_state_name(uint8_t state)
{
    static const char *const n[] = {"error-active", "error-warning", "error-passive", "BUS-OFF"};
    return state < 4 ? n[state] : "?";
}
