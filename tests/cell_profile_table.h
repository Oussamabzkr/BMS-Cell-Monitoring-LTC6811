/* cell_profile_table.h - 12-Cell Dynamic Discharge Profile */
#ifndef CELL_PROFILE_TABLE_H
#define CELL_PROFILE_TABLE_H

#include <stdint.h>

#define PROFILE_STEPS 10
#define TOTAL_CELLS   12

/* 12-Cell voltages across 10 discharge steps (1 LSB = 100 uV) */
/* Cell 4 has reduced capacity (discharges faster) to trigger weak cell behavior */
static const uint16_t DISCHARGE_PROFILE[PROFILE_STEPS][TOTAL_CELLS] = {
    /* Step 0: 100% SOC */
    {42000, 41900, 42000, 41800, 42000, 41950, 42000, 41900, 42000, 41850, 42000, 41900},
    /* Step 1: 90% SOC */
    {40500, 40400, 40500, 40100, 40500, 40450, 40500, 40400, 40500, 40350, 40500, 40400},
    /* Step 2: 80% SOC */
    {39200, 39100, 39200, 38700, 39200, 39150, 39200, 39100, 39200, 39050, 39200, 39100},
    /* Step 3: 70% SOC */
    {38300, 38200, 38300, 37600, 38300, 38250, 38300, 38200, 38300, 38150, 38300, 38200},
    /* Step 4: 60% SOC */
    {37600, 37500, 37600, 36800, 37600, 37550, 37600, 37500, 37600, 37450, 37600, 37500},
    /* Step 5: 50% SOC */
    {37000, 36900, 37000, 36000, 37000, 36950, 37000, 36900, 37000, 36850, 37000, 36900},
    /* Step 6: 40% SOC */
    {36500, 36400, 36500, 35100, 36500, 36450, 36500, 36400, 36500, 36350, 36500, 36400},
    /* Step 7: 30% SOC */
    {35800, 35700, 35800, 34000, 35800, 35750, 35800, 35700, 35800, 35650, 35800, 35700},
    /* Step 8: 20% SOC */
    {34800, 34700, 34800, 32500, 34800, 34750, 34800, 34700, 34800, 34650, 34800, 34700},
    /* Step 9: 10% SOC (Undervoltage warning threshold) */
    {33000, 32900, 33000, 29500, 33000, 32950, 33000, 32900, 33000, 32850, 33000, 32900}
};

#endif
