#include <stdio.h>
#include <string.h>
#include <assert.h>
#include "can_timing.h"
#include "bms_can_pack.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

static void test_timing(void)
{
    CAN_Timing_t t;
    /* F407 on HSI, no PLL (your current main.c): APB1 = 16 MHz */
    CHECK(CAN_CalcTiming(16000000, 500000, &t) == 0);
    CHECK(16000000u / ((uint32_t)t.brp * t.tq) == 500000u);
    printf("  16 MHz : BRP=%u tq=%u BS1=%u BS2=%u SJW=%u\n", t.brp, t.tq, t.bs1, t.bs2, t.sjw);
    /* F407 at 168 MHz: APB1 = 42 MHz (what the old driver assumed) */
    CHECK(CAN_CalcTiming(42000000, 500000, &t) == 0);
    CHECK(42000000u / ((uint32_t)t.brp * t.tq) == 500000u);
    printf("  42 MHz : BRP=%u tq=%u BS1=%u BS2=%u SJW=%u\n", t.brp, t.tq, t.bs1, t.bs2, t.sjw);
    /* Blue Pill: APB1 = 36 MHz */
    CHECK(CAN_CalcTiming(36000000, 500000, &t) == 0);
    CHECK(36000000u / ((uint32_t)t.brp * t.tq) == 500000u);
    printf("  36 MHz : BRP=%u tq=%u BS1=%u BS2=%u SJW=%u\n", t.brp, t.tq, t.bs1, t.bs2, t.sjw);
    /* No exact solution must be reported, not silently rounded */
    CHECK(CAN_CalcTiming(17000000, 500000, &t) != 0);
    /* The OLD driver on a 16 MHz clock: BRP=6, 14 tq */
    printf("  old driver at 16 MHz would give %lu bit/s\n", 16000000ul / (6 * 14));
    CHECK(16000000ul / (6 * 14) != 500000ul);
}

static void test_pack(void)
{
    LTC6811_PackData_t pk; BMS_AppState_t app; BMS_SOC_State_t soc;
    CAN_Frame_t f[4];
    memset(&pk, 0, sizeof pk); memset(&app, 0, sizeof app); memset(&soc, 0, sizeof soc);

    for (int i = 0; i < 12; i++) pk.cell_voltage_mv[i] = 3500 + i * 10;   /* 3500..3610 */
    pk.cell_voltage_mv[5] = 4210;                                          /* max */
    pk.cell_voltage_mv[2] = 2950;                                          /* min */
    app.fault_flags   = BMS_FAULT_OV | BMS_FAULT_COMM_LOSS;                /* 0x11 */
    app.balancing_mask = 0xA05;                                            /* C1,C3,C10,C12 */
    soc.pack_soc = 55.5f;

    BMS_CAN_BuildFrames(f, &pk, &app, &soc, 0x0B);

    CHECK(f[0].id == 0x200 && f[0].dlc == 8);
    CHECK((f[0].data[0] & 0x0F) == 0x0B);            /* alive */
    CHECK((f[0].data[0] >> 4)   == 0x0A);            /* bal 9..12 = 0xA */
    CHECK(f[0].data[1] == 0x11);                     /* faults */
    CHECK(f[0].data[2] == 111);                      /* 55.5 % -> 111 * 0.5 */
    CHECK((f[0].data[3] | (f[0].data[4] << 8)) == 2950);
    CHECK((f[0].data[5] | (f[0].data[6] << 8)) == 4210);
    CHECK(f[0].data[7] == 0x05);                     /* bal 1..8 */

    CHECK(f[1].id == 0x201 && f[2].id == 0x202 && f[3].id == 0x203);
    for (int g = 0; g < 3; g++)
        for (int i = 0; i < 4; i++)
            CHECK((uint32_t)(f[1+g].data[2*i] | (f[1+g].data[2*i+1] << 8)) == pk.cell_voltage_mv[g*4+i]);

    /* saturation and clamping, never wrap */
    pk.cell_voltage_mv[0] = 70000; soc.pack_soc = 140.0f;
    BMS_CAN_BuildFrames(f, &pk, &app, &soc, 0);
    CHECK((f[0].data[5] | (f[0].data[6] << 8)) == 0xFFFF);
    CHECK(f[0].data[2] == 200);
    soc.pack_soc = -3.0f;
    BMS_CAN_BuildFrames(f, &pk, &app, &soc, 0);
    CHECK(f[0].data[2] == 0);

    /* write one reference set for the DBC cross-check */
    for (int i = 0; i < 12; i++) pk.cell_voltage_mv[i] = 3500 + i * 10;
    pk.cell_voltage_mv[5] = 4210; pk.cell_voltage_mv[2] = 2950;
    soc.pack_soc = 55.5f;
    BMS_CAN_BuildFrames(f, &pk, &app, &soc, 0x0B);
    FILE *o = fopen("frames.txt", "w");
    for (int i = 0; i < 4; i++) {
        fprintf(o, "%03X", (unsigned)f[i].id);
        for (int b = 0; b < 8; b++) fprintf(o, " %02X", f[i].data[b]);
        fprintf(o, "\n");
    }
    fclose(o);
}

int main(void)
{
    printf("timing:\n"); test_timing();
    printf("pack:\n");   test_pack();
    if (fails) { printf("%d FAILED\n", fails); return 1; }
    printf("ALL PASS\n");
    return 0;
}
