#ifndef LTC6811_H
#define LTC6811_H

#include <stdint.h>

#define TOTAL_CELLS          12
#define LTC6811_PEC_ERROR    -1
#define LTC6811_OK           0

typedef struct {
    uint16_t cell_voltage_raw[TOTAL_CELLS]; /* Raw ADC value (1 LSB = 100uV) */
    uint32_t cell_voltage_mv[TOTAL_CELLS];  /* Converted to mV */
    uint16_t gpio_raw[3];                   /* Auxiliary GPIO (Temperatures) */
    uint32_t gpio_mv[3];
    uint32_t pec_error_count;               /* PEC rejection counter */
} LTC6811_PackData_t;

void LTC6811_Init(void);
void LTC6811_Wakeup(void);
int LTC6811_StartCellADC(void);
int LTC6811_ReadAllCells(LTC6811_PackData_t *pack);
int LTC6811_ReadAux(LTC6811_PackData_t *pack);

#endif
