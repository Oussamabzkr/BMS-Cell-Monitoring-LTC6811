#ifndef CAN_TIMING_H
#define CAN_TIMING_H
#include <stdint.h>

typedef struct {
    uint16_t brp;   /* prescaler 1..1024 */
    uint8_t  bs1;   /* time segment 1: 1..16 tq */
    uint8_t  bs2;   /* time segment 2: 1..8 tq  */
    uint8_t  sjw;   /* resync jump width: 1..4 tq */
    uint8_t  tq;    /* total time quanta per bit */
} CAN_Timing_t;

/* Finds an EXACT bit rate (0 % error) from the APB1 clock.
 * Returns 0 on success, -1 if no exact solution exists. Pure C, no hardware. */
int CAN_CalcTiming(uint32_t pclk_hz, uint32_t bitrate, CAN_Timing_t *t);

#endif
