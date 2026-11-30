/*
 * Modulmag – CAN (bxCAN, PA11 RX / PA12 TX, MP_BITRATE = 500 kbit/s, D127).
 * Vétel: megszakításból körpufferbe; adás: saját sor, a főciklus (can_hw_poll) tölti a három postafiókot
 * (FIFO-sorrend). Bus-off után a hardver magától visszaáll (ABOM).
 */
#ifndef CAN_HW_H
#define CAN_HW_H

#include <stdbool.h>
#include <stdint.h>

#include "mp_proto.h"

#ifdef __cplusplus
extern "C" {
#endif

bool can_hw_init(void);
bool can_hw_send(const mp_frame_t *f); /* sorba tesz; hamis = tele a sor */
bool can_hw_recv(mp_frame_t *f);
void can_hw_poll(void);                /* a főciklusból: postafiókok feltöltése */

uint16_t can_hw_errors(void);   /* TEC << 8 | REC (MP_REG_CAN_ERRORS) */
uint16_t can_hw_busoffs(void);  /* bus-off események száma */
uint32_t can_hw_dropped(void);  /* tele sor miatt eldobott (adás + vétel) */

#ifdef __cplusplus
}
#endif

#endif /* CAN_HW_H */
