#ifndef CAN_DRIVER_H
#define CAN_DRIVER_H

#include "stm32f4xx.h"
#include <stdint.h>
#include "can_frame.h"

#define CAN_BITRATE   500000U

typedef enum {
    CAN_MODE_NORMAL   = 0,
    CAN_MODE_LOOPBACK = 1,   /* TX frames come back to our own RX FIFO, nothing on the pins */
    CAN_MODE_SILENT   = 2    /* listen only */
} CAN_Mode_t;

typedef struct {
    uint8_t  tec;            /* transmit error counter */
    uint8_t  rec;            /* receive error counter  */
    uint8_t  lec;            /* last error code: 0 none,1 stuff,2 form,3 ack,4 bit rec,5 bit dom,6 crc */
    uint8_t  bus_off;
    uint8_t  err_passive;
    uint32_t tx_dropped;     /* frames refused because no mailbox became free */
} CAN_Diag_t;

/* Bit timing is computed from the real APB1 clock, so it stays correct
 * if the system clock configuration changes. Returns 0 ok, -1 error. */
int  CAN1_Init(CAN_Mode_t mode);

/* Non-destructive: waits a bounded time for a free mailbox, never aborts a
 * pending frame. Returns 0 queued, -1 no mailbox, -2 bad frame. */
int  CAN1_Transmit(const CAN_Frame_t *frame);

/* Polling receive from FIFO0. Returns 1 if a frame was read, 0 if empty. */
int  CAN1_Receive(CAN_Frame_t *frame);

/* Loopback self-test: returns 0 if a frame sent comes back unchanged.
 * Leaves the peripheral in loopback mode: call CAN1_Init(CAN_MODE_NORMAL) after. */
int  CAN1_SelfTestLoopback(void);

void CAN1_GetDiag(CAN_Diag_t *d);
uint32_t CAN1_GetBitrateActual(void);

#endif
