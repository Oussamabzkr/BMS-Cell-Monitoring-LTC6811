#include "bms_control.h"

int BMS_Control_IsClear(uint32_t id, uint8_t dlc, const uint8_t *data)
{
    return (id == BMS_CTRL_ID_CLEAR && dlc >= 1 && data[0] == BMS_CTRL_CLEAR_KEY);
}

#ifndef HOST_TEST
#include "can_driver.h"
int BMS_Control_Poll(BMS_AppState_t *app)
{
    CAN_Frame_t f;
    int n = 0;
    while (CAN1_Receive(&f)) {
        if (BMS_Control_IsClear(f.id, f.dlc, f.data)) {
            BMS_App_Init(app);
            n++;
        }
    }
    return n;
}
#endif
