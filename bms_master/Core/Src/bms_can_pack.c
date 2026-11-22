#include "bms_can_pack.h"

#ifndef HOST_TEST
#include "can_driver.h"
#endif

static uint8_t alive_counter = 0;

static void put_u16_le(uint8_t *p, uint32_t v)
{
    if (v > 0xFFFF) v = 0xFFFF;          /* saturate, never wrap */
    p[0] = (uint8_t)(v & 0xFF);
    p[1] = (uint8_t)(v >> 8);
}

void BMS_CAN_BuildFrames(CAN_Frame_t out[BMS_CAN_FRAME_COUNT],
                         const LTC6811_PackData_t *pack,
                         const BMS_AppState_t *app,
                         const BMS_SOC_State_t *soc,
                         uint8_t alive)
{
    uint32_t min_v = 0xFFFFFFFFu, max_v = 0;
    for (int i = 0; i < TOTAL_CELLS; i++) {
        uint32_t v = pack->cell_voltage_mv[i];
        if (v < min_v) min_v = v;
        if (v > max_v) max_v = v;
    }

    /* SOC in 0.5 % steps, clamped to 0..100 % */
    float s = soc->pack_soc;
    if (s < 0.0f)   s = 0.0f;
    if (s > 100.0f) s = 100.0f;
    uint8_t soc_byte = (uint8_t)(s * 2.0f + 0.5f);

    /* 0x200 BMS_Status
     * byte0: bits0-3 alive, bits4-7 balancing cells 9..12
     * byte1: fault flags (bit0 OV, 1 UV, 2 OT, 3 open wire, 4 comm loss)
     * byte2: SOC (0.5 % per bit)
     * byte3-4: min cell mV (LE)   byte5-6: max cell mV (LE)
     * byte7: balancing cells 1..8 */
    CAN_Frame_t *f = &out[0];
    f->id  = BMS_CAN_ID_STATUS;
    f->dlc = 8;
    f->data[0] = (uint8_t)((alive & 0x0F) | (((app->balancing_mask >> 8) & 0x0F) << 4));
    f->data[1] = app->fault_flags;
    f->data[2] = soc_byte;
    put_u16_le(&f->data[3], min_v);
    put_u16_le(&f->data[5], max_v);
    f->data[7] = (uint8_t)(app->balancing_mask & 0xFF);

    /* 0x201..0x203: four cells per frame, mV, little endian */
    for (int g = 0; g < 3; g++) {
        f = &out[1 + g];
        f->id  = BMS_CAN_ID_CELLS_1 + g;
        f->dlc = 8;
        for (int i = 0; i < 4; i++) {
            put_u16_le(&f->data[i * 2], pack->cell_voltage_mv[g * 4 + i]);
        }
    }
}

#ifndef HOST_TEST
int BMS_CAN_SendAll(const LTC6811_PackData_t *pack,
                    const BMS_AppState_t *app,
                    const BMS_SOC_State_t *soc)
{
    CAN_Frame_t frames[BMS_CAN_FRAME_COUNT];
    int failed = 0;

    alive_counter = (uint8_t)((alive_counter + 1) & 0x0F);
    BMS_CAN_BuildFrames(frames, pack, app, soc, alive_counter);

    for (int i = 0; i < BMS_CAN_FRAME_COUNT; i++) {
        if (CAN1_Transmit(&frames[i]) != 0) failed++;
    }
    return failed;
}
#else
int BMS_CAN_SendAll(const LTC6811_PackData_t *pack, const BMS_AppState_t *app, const BMS_SOC_State_t *soc)
{ (void)pack; (void)app; (void)soc; (void)alive_counter; return 0; }
#endif
