#ifndef BMS_CAN_PACK_H
#define BMS_CAN_PACK_H

#include <stdint.h>
#include "can_frame.h"
#include "ltc6811.h"
#include "bms_app.h"
#include "bms_soc.h"

#define BMS_CAN_ID_STATUS   0x200
#define BMS_CAN_ID_CELLS_1  0x201   /* cells 1..4  */
#define BMS_CAN_ID_CELLS_2  0x202   /* cells 5..8  */
#define BMS_CAN_ID_CELLS_3  0x203   /* cells 9..12 */
#define BMS_CAN_FRAME_COUNT 4

/* Pure function (no hardware): fills out[0..3]. Testable on the PC with gcc. */
void BMS_CAN_BuildFrames(CAN_Frame_t out[BMS_CAN_FRAME_COUNT],
                         const LTC6811_PackData_t *pack,
                         const BMS_AppState_t *app,
                         const BMS_SOC_State_t *soc,
                         uint8_t alive_counter);

/* Builds and transmits the 4 frames, increments the alive counter once per call.
 * Returns the number of frames that could NOT be queued (0 = all good). */
int BMS_CAN_SendAll(const LTC6811_PackData_t *pack,
                    const BMS_AppState_t *app,
                    const BMS_SOC_State_t *soc);

#endif
