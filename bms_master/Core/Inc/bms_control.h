#ifndef BMS_CONTROL_H
#define BMS_CONTROL_H
#include <stdint.h>
#include "bms_app.h"

/* Control frames the BMS master accepts (A9 fault-injection tests):
 *   0x7F1  data[0] = 0xA5  -> clear latched faults and debounce counters (BMS_App_Init)
 * Everything else received (for example 0x7F0, meant for the AFE node) is ignored. */
#define BMS_CTRL_ID_CLEAR   0x7F1
#define BMS_CTRL_CLEAR_KEY  0xA5

/* Drains the CAN RX FIFO. Call every main-loop pass. Returns number of clear commands executed. */
int BMS_Control_Poll(BMS_AppState_t *app);

/* Pure decision function, host-testable. Returns 1 if the frame is a valid clear command. */
int BMS_Control_IsClear(uint32_t id, uint8_t dlc, const uint8_t *data);

#endif
