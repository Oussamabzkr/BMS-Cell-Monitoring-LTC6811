#include "bms_soc.h"

void BMS_SOC_Init(BMS_SOC_State_t *soc) {
    for (int i = 0; i < 12; i++) {
        soc->cell_soc[i] = 100.0f;
    }
    soc->pack_soc = 100.0f;
}

/* Piecewise linear OCV-to-SOC mapping */
static float VoltageToSOC(uint32_t mv) {
    if (mv >= 4200) return 100.0f;
    if (mv <= 3000) return 0.0f;
    if (mv >= 3700) {
        return 50.0f + ((float)(mv - 3700) / (4200 - 3700)) * 50.0f;
    } else {
        return 0.0f + ((float)(mv - 3000) / (3700 - 3000)) * 50.0f;
    }
}

void BMS_SOC_Update(BMS_SOC_State_t *soc, const uint32_t cell_mv[12]) {
    float min_soc = 100.0f;

    for (int i = 0; i < 12; i++) {
        soc->cell_soc[i] = VoltageToSOC(cell_mv[i]);
        if (soc->cell_soc[i] < min_soc) {
            min_soc = soc->cell_soc[i];
        }
    }
    soc->pack_soc = min_soc;
}
