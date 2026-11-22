#ifndef PEC15_H
#define PEC15_H

#include <stdint.h>
#include <stddef.h>

uint16_t pec15_calc(const uint8_t *data, size_t len);
int pec15_verify(const uint8_t *data_with_pec, size_t total_len);

#endif
