/* Modulmag – CAN (lásd can_hw.h) */
#include "can_hw.h"

#include <stdio.h>
#include <string.h>

#include "board.h"

#define RXQ_LEN 32
#define TXQ_LEN 32

static CAN_HandleTypeDef s_can;
static mp_frame_t s_rxq[RXQ_LEN];
static volatile uint8_t s_rx_head, s_rx_tail;
static mp_frame_t s_txq[TXQ_LEN];
static uint8_t s_tx_head, s_tx_tail; /* csak a főciklus használja */
static volatile uint16_t s_busoff;
static volatile uint32_t s_dropped;

bool can_hw_init(void)
{
    __HAL_RCC_CAN1_CLK_ENABLE();
    GPIO_InitTypeDef g = {0};
    g.Pin = GPIO_PIN_11 | GPIO_PIN_12;
    g.Mode = GPIO_MODE_AF_PP;
    g.Pull = GPIO_NOPULL; /* a TX-en külső 10 k felhúzás (R1) */
    g.Speed = GPIO_SPEED_FREQ_HIGH;
    g.Alternate = GPIO_AF9_CAN1;
    HAL_GPIO_Init(GPIOA, &g);

    /* PCLK1 80 MHz / 10 = 8 MHz → 16 tq (1 + 13 + 2) = 500 kbit/s, mintavétel 87,5 % (CANopen-ajánlás) */
    s_can.Instance = CAN1;
    s_can.Init.Prescaler = BOARD_SYSCLK_HZ / (MP_BITRATE * 16u);
    s_can.Init.Mode = CAN_MODE_NORMAL;
    s_can.Init.SyncJumpWidth = CAN_SJW_2TQ;
    s_can.Init.TimeSeg1 = CAN_BS1_13TQ;
    s_can.Init.TimeSeg2 = CAN_BS2_2TQ;
    s_can.Init.TimeTriggeredMode = DISABLE;
    s_can.Init.AutoBusOff = ENABLE;
    s_can.Init.AutoWakeUp = DISABLE;
    s_can.Init.AutoRetransmission = ENABLE;
    s_can.Init.ReceiveFifoLocked = DISABLE;
    s_can.Init.TransmitFifoPriority = ENABLE; /* a küldés sorrendjében */
    if (HAL_CAN_Init(&s_can) != HAL_OK) return false;

    /* minden keret átmegy (11 és 29 bites is); a szűrést a protokoll végzi */
    CAN_FilterTypeDef f = {0};
    f.FilterBank = 0;
    f.FilterMode = CAN_FILTERMODE_IDMASK;
    f.FilterScale = CAN_FILTERSCALE_32BIT;
    f.FilterFIFOAssignment = CAN_RX_FIFO0;
    f.FilterActivation = ENABLE;
    f.SlaveStartFilterBank = 14;
    if (HAL_CAN_ConfigFilter(&s_can, &f) != HAL_OK) return false;

    HAL_NVIC_SetPriority(CAN1_RX0_IRQn, 2, 0);
    HAL_NVIC_EnableIRQ(CAN1_RX0_IRQn);
    HAL_NVIC_SetPriority(CAN1_SCE_IRQn, 3, 0);
    HAL_NVIC_EnableIRQ(CAN1_SCE_IRQn);
    if (HAL_CAN_ActivateNotification(&s_can, CAN_IT_RX_FIFO0_MSG_PENDING | CAN_IT_BUSOFF | CAN_IT_ERROR) != HAL_OK)
        return false;
    return HAL_CAN_Start(&s_can) == HAL_OK;
}

bool can_hw_send(const mp_frame_t *f)
{
    uint8_t n = (uint8_t)((s_tx_head + 1u) % TXQ_LEN);
    if (n == s_tx_tail) {
        s_dropped++;
        return false;
    }
    s_txq[s_tx_head] = *f;
    s_tx_head = n;
    can_hw_poll();
    return true;
}

void can_hw_poll(void)
{
    while (s_tx_tail != s_tx_head && HAL_CAN_GetTxMailboxesFreeLevel(&s_can) > 0) {
        const mp_frame_t *f = &s_txq[s_tx_tail];
        CAN_TxHeaderTypeDef h = {0};
        if (f->ext) {
            h.ExtId = f->id;
            h.IDE = CAN_ID_EXT;
        } else {
            h.StdId = f->id;
            h.IDE = CAN_ID_STD;
        }
        h.RTR = CAN_RTR_DATA;
        h.DLC = f->len;
        uint32_t mb;
        if (HAL_CAN_AddTxMessage(&s_can, &h, (uint8_t *)f->data, &mb) != HAL_OK) break;
        s_tx_tail = (uint8_t)((s_tx_tail + 1u) % TXQ_LEN);
    }
}

bool can_hw_recv(mp_frame_t *f)
{
    if (s_rx_tail == s_rx_head) return false;
    *f = s_rxq[s_rx_tail];
    s_rx_tail = (uint8_t)((s_rx_tail + 1u) % RXQ_LEN);
    return true;
}

uint16_t can_hw_errors(void)
{
    uint32_t esr = s_can.Instance->ESR;
    uint8_t tec = (uint8_t)((esr & CAN_ESR_TEC) >> CAN_ESR_TEC_Pos);
    uint8_t rec = (uint8_t)((esr & CAN_ESR_REC) >> CAN_ESR_REC_Pos);
    return (uint16_t)(tec << 8 | rec);
}

uint16_t can_hw_busoffs(void) { return s_busoff; }
uint32_t can_hw_dropped(void) { return s_dropped; }

/* ---- megszakítások ---- */

void HAL_CAN_RxFifo0MsgPendingCallback(CAN_HandleTypeDef *h)
{
    CAN_RxHeaderTypeDef rh;
    uint8_t d[8];
    while (HAL_CAN_GetRxFifoFillLevel(h, CAN_RX_FIFO0) > 0) {
        if (HAL_CAN_GetRxMessage(h, CAN_RX_FIFO0, &rh, d) != HAL_OK) break;
        if (rh.RTR != CAN_RTR_DATA) continue;
        uint8_t n = (uint8_t)((s_rx_head + 1u) % RXQ_LEN);
        if (n == s_rx_tail) {
            s_dropped++;
            continue;
        }
        mp_frame_t *f = &s_rxq[s_rx_head];
        f->ext = rh.IDE == CAN_ID_EXT;
        f->id = f->ext ? rh.ExtId : rh.StdId;
        f->len = (uint8_t)(rh.DLC > 8 ? 8 : rh.DLC);
        memcpy(f->data, d, f->len);
        s_rx_head = n;
    }
}

void HAL_CAN_ErrorCallback(CAN_HandleTypeDef *h)
{
    if (h->ErrorCode & HAL_CAN_ERROR_BOF) s_busoff++;
    h->ErrorCode = HAL_CAN_ERROR_NONE;
}

void CAN1_RX0_IRQHandler(void) { HAL_CAN_IRQHandler(&s_can); }
void CAN1_SCE_IRQHandler(void) { HAL_CAN_IRQHandler(&s_can); }
