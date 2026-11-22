#ifndef BMS_APP_H
#define BMS_APP_H

#include <stdint.h>
#include "ltc6811.h"

#define OV_THRESHOLD_MV       4200
#define UV_THRESHOLD_MV       3000
#define OT_THRESHOLD_MV       4000
#define OPEN_WIRE_SAT_MV      6000
#define DEBOUNCE_LIMIT        3     /* 3 cycles x 100 ms = 300 ms d'anti-rebond */
#define BALANCING_MIN_MV      3800
#define BALANCING_DELTA_MV    50

typedef enum {
    BMS_FAULT_NONE      = 0x00,
    BMS_FAULT_OV        = 0x01,
    BMS_FAULT_UV        = 0x02,
    BMS_FAULT_OT        = 0x04,
    BMS_FAULT_OPEN_WIRE = 0x08,
    BMS_FAULT_COMM_LOSS = 0x10
} BMS_FaultFlags_t;

typedef struct {
    uint8_t fault_flags;
    uint16_t balancing_mask;       /* Bitmask : bit 0 = cellule 1 */
    uint8_t comm_loss_counter;
    uint8_t ov_debounce[TOTAL_CELLS];
    uint8_t uv_debounce[TOTAL_CELLS];
    uint8_t open_wire_debounce[TOTAL_CELLS];
    uint8_t ot_debounce;
} BMS_AppState_t;

void BMS_App_Init(BMS_AppState_t *app);
void BMS_App_Process(BMS_AppState_t *app, LTC6811_PackData_t *pack, int read_status);

#endif
