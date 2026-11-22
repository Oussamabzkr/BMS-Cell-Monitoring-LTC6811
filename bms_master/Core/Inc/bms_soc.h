#ifndef BMS_SOC_H
#define BMS_SOC_H

#include <stdint.h>

typedef struct {
    float cell_soc[12];  /* Individual cell SOC (0.0% to 100.0%) */
    float pack_soc;      /* Minimum cell SOC (governs usable pack capacity) */
} BMS_SOC_State_t;

void BMS_SOC_Init(BMS_SOC_State_t *soc);
void BMS_SOC_Update(BMS_SOC_State_t *soc, const uint32_t cell_mv[12]);

#endif
