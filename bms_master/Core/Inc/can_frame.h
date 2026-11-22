#ifndef CAN_FRAME_H
#define CAN_FRAME_H
#include <stdint.h>

typedef struct {
    uint32_t id;       /* standard 11-bit identifier */
    uint8_t  dlc;      /* 0..8 */
    uint8_t  data[8];
} CAN_Frame_t;

#endif
