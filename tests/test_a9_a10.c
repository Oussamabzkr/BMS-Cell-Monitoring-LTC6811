#include <stdio.h>
#include <string.h>
#include "timing_dwt.h"
#include "bms_control.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

int main(void)
{
    /* cycles -> ns */
    CHECK(Timing_CyclesToNs(168, 168000000u) == 1000u);          /* 168 cycles at 168 MHz = 1 us */
    CHECK(Timing_CyclesToNs(16000, 16000000u) == 1000000u);      /* 1 ms at 16 MHz */

    /* min / avg / max */
    Timing_Stat_t s; Timing_Reset(&s);
    uint32_t v[] = {100, 300, 200};
    for (int i = 0; i < 3; i++) Timing_Add(&s, v[i]);
    CHECK(s.min_cyc == 100 && s.max_cyc == 300 && s.count == 3 && (s.sum_cyc / s.count) == 200);
    Timing_Reset(&s);
    CHECK(s.count == 0 && s.min_cyc == 0xFFFFFFFFu);

    /* control frame decision */
    uint8_t ok[1] = {0xA5}, bad[1] = {0x5A};
    CHECK(BMS_Control_IsClear(0x7F1, 1, ok) == 1);
    CHECK(BMS_Control_IsClear(0x7F1, 1, bad) == 0);      /* wrong key */
    CHECK(BMS_Control_IsClear(0x7F0, 1, ok) == 0);       /* AFE control frame is not ours */
    CHECK(BMS_Control_IsClear(0x7F1, 0, ok) == 0);       /* empty frame */

    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("a9/a10 C tests: ALL PASS\n");
    return 0;
}
