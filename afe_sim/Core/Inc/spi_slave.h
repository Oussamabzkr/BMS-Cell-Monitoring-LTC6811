#ifndef SPI_SLAVE_H
#define SPI_SLAVE_H

#include "stm32f1xx.h"
#include <stdint.h>

typedef enum {
    AFE_FAULT_NONE       = 0,
    AFE_FAULT_BAD_PEC    = 1,
    AFE_FAULT_STUCK_CELL = 2,
    AFE_FAULT_OPEN_WIRE  = 3,
    AFE_FAULT_SILENCE    = 4,
    AFE_FAULT_OVERTEMP   = 5,   /* aux channel 0 reads 4200 mV  -> BMS OT  */
    AFE_FAULT_OVERVOLT   = 6    /* cell 1 reads 4300 mV         -> BMS OV  */
} AFE_FaultMode_t;

extern volatile AFE_FaultMode_t current_fault_mode;

void SPI1_Slave_Init(void);
void Set_Fault_Mode(AFE_FaultMode_t mode);
void AFE_UpdateProfileStep(uint32_t current_tick_ms);

/* step 0..PROFILE_STEPS-1 freezes the discharge profile on that step (repeatable tests);
 * 0xFF lets it run again (advances every 3 s). */
void AFE_SetProfileHold(uint8_t step);
uint8_t AFE_GetProfileHold(void);

#endif
