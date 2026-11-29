/*
 * Vezérlő – CAN (TWAI0, GPIO18 TX / GPIO19 RX) az ESP-IDF 5.5 új TWAI-meghajtójával (esp_twai_onchip).
 *   NORMAL   – rendes résztvevő (nyugtáz);
 *   SELFTEST – nyugta nélkül ad, és a saját keretét a buszról (a transceiveren át) visszaolvassa: a GPIO-k, a
 *              TCAN1044AV és a tápja (JP2/JP3) ellenőrzése más node nélkül;
 *   LISTEN   – csak hallgat (nem nyugtáz, nem ad).
 * A vett keretek egy FreeRTOS-sorba kerülnek (mp_frame_t).
 * Adás: saját szoftveres sor + egy kis „pumpa” feladat, amely csak akkor ad át keretet a meghajtónak, amikor az
 * előző már kiment (on_tx_done). Így a meghajtó saját adási sora mindig üres: az IDF 5.5.5 esp_twai_onchip-jében
 * a sorba tett keret és a „második esély” ellenőrzése között versenyhelyzet van (ha a megszakítás közben kiveszi
 * ÉS le is zárja a keretet – pl. nyugta nélküli buszon –, assert: „should always get frame at this moment”).
 */
#include <string.h>

#include "esp_twai.h"
#include "esp_twai_onchip.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "vh.h"

#define RXQ_LEN 64
#define TX_DEPTH 4  /* a meghajtó sora – a pumpa miatt üres marad */
#define SOFTQ_LEN 32 /* a saját adási sor */
#define TX_STUCK_MS 100 /* ha ennyi ideig nincs on_tx_done (pl. bus-off), a pumpa továbblép */

typedef struct {
    twai_frame_t f;
    uint8_t data[8];
} tx_slot_t;

static twai_node_handle_t s_node;
static QueueHandle_t s_rxq;
static tx_slot_t s_tx; /* a meghajtónál lévő (egyetlen) keret – a mutatóját a meghajtó tartja */
static mp_frame_t s_softq[SOFTQ_LEN];
static volatile unsigned s_sq_head, s_sq_tail;
static portMUX_TYPE s_sq_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool s_busy; /* keret a meghajtónál, még nincs on_tx_done */
static SemaphoreHandle_t s_kick, s_lock;
static TaskHandle_t s_pump;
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
    s_busy = false;
    BaseType_t woken = pdFALSE;
    if (s_kick) xSemaphoreGiveFromISR(s_kick, &woken);
    return woken == pdTRUE;
}

static bool sq_pop(mp_frame_t *f)
{
    bool ok = false;
    portENTER_CRITICAL(&s_sq_mux);
    if (s_sq_tail != s_sq_head) {
        *f = s_softq[s_sq_tail];
        s_sq_tail = (s_sq_tail + 1) % SOFTQ_LEN;
        ok = true;
    }
    portEXIT_CRITICAL(&s_sq_mux);
    return ok;
}

static bool sq_push(const mp_frame_t *f)
{
    bool ok = false;
    portENTER_CRITICAL(&s_sq_mux);
    unsigned n = (s_sq_head + 1) % SOFTQ_LEN;
    if (n != s_sq_tail) {
        s_softq[s_sq_head] = *f;
        s_sq_head = n;
        ok = true;
    }
    portEXIT_CRITICAL(&s_sq_mux);
    return ok;
}

static bool sq_empty(void) { return s_sq_tail == s_sq_head; }

/* a pumpa: egyszerre egy keret a meghajtónál */
static void pump_task(void *arg)
{
    (void)arg;
    TickType_t busy_since = 0;
    for (;;) {
        xSemaphoreTake(s_kick, pdMS_TO_TICKS(20));
        if (s_busy) {
            if ((xTaskGetTickCount() - busy_since) < pdMS_TO_TICKS(TX_STUCK_MS)) continue;
            s_busy = false; /* elveszett az on_tx_done (bus-off, leállítás) */
        }
        xSemaphoreTake(s_lock, portMAX_DELAY);
        mp_frame_t f;
        while (!s_busy && sq_pop(&f)) {
            if (!s_node) continue; /* nincs meghajtó: eldobjuk */
            if (s_st.state == TWAI_ERROR_BUS_OFF) { /* bus-off: csendben eldobjuk (a meghajtó hibát logolna) */
                s_st.tx_fail++;
                continue;
            }
            memset(&s_tx, 0, sizeof s_tx);
            memcpy(s_tx.data, f.data, f.len);
            s_tx.f.header.id = f.id;
            s_tx.f.header.ide = f.ext ? 1 : 0;
            s_tx.f.header.dlc = f.len;
            s_tx.f.buffer = s_tx.data;
            s_tx.f.buffer_len = f.len;
            s_busy = true;
            busy_since = xTaskGetTickCount();
            if (twai_node_transmit(s_node, &s_tx.f, 0) != ESP_OK) {
                s_busy = false;
                s_st.tx_fail++;
            }
        }
        xSemaphoreGive(s_lock);
    }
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
    if (!s_kick) s_kick = xSemaphoreCreateBinary();
    if (!s_lock) s_lock = xSemaphoreCreateMutex();
    if (!s_kick || !s_lock) return ESP_ERR_NO_MEM;
    if (!s_pump && xTaskCreate(pump_task, "can_tx", 2560, NULL, 12, &s_pump) != pdPASS) return ESP_ERR_NO_MEM;
    s_sq_head = s_sq_tail = 0;
    s_busy = false;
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
    for (int i = 0; i < 20 && (!sq_empty() || s_busy); i++) vTaskDelay(pdMS_TO_TICKS(5)); /* kiürül a sor */
    xSemaphoreTake(s_lock, portMAX_DELAY);
    twai_node_transmit_wait_all_done(s_node, 100);
    twai_node_disable(s_node);
    twai_node_delete(s_node);
    s_node = NULL;
    s_busy = false;
    s_sq_head = s_sq_tail = 0;
    s_st.running = false;
    xSemaphoreGive(s_lock);
}

/* sorba teszi a keretet (a pumpa adja ki); ESP_OK = a sorban van, nem azt jelenti, hogy ki is ment */
esp_err_t vh_can_send(const mp_frame_t *f, int timeout_ms)
{
    if (!s_node) return ESP_ERR_INVALID_STATE;
    if (f->len > 8) return ESP_ERR_INVALID_ARG;
    TickType_t t0 = xTaskGetTickCount();
    while (!sq_push(f)) {
        if (timeout_ms >= 0 && (xTaskGetTickCount() - t0) >= pdMS_TO_TICKS(timeout_ms)) return ESP_ERR_TIMEOUT;
        vTaskDelay(1);
    }
    xSemaphoreGive(s_kick);
    return ESP_OK;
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
