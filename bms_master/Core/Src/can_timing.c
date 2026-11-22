#include "can_timing.h"

int CAN_CalcTiming(uint32_t pclk_hz, uint32_t bitrate, CAN_Timing_t *t)
{
    if (!t || bitrate == 0) return -1;

    for (uint32_t tq = 16; tq >= 8; tq--) {
        uint32_t div = bitrate * tq;
        if (pclk_hz % div != 0) continue;

        uint32_t brp = pclk_hz / div;
        if (brp < 1 || brp > 1024) continue;

        uint32_t bs2 = (tq + 4) / 8;          /* sample point about 80-88 % */
        uint32_t bs1 = tq - 1 - bs2;
        if (bs1 < 1 || bs1 > 16 || bs2 < 1 || bs2 > 8) continue;

        t->brp = (uint16_t)brp;
        t->bs1 = (uint8_t)bs1;
        t->bs2 = (uint8_t)bs2;
        t->sjw = (uint8_t)(bs2 > 4 ? 4 : bs2);
        t->tq  = (uint8_t)tq;
        return 0;
    }
    return -1;
}
