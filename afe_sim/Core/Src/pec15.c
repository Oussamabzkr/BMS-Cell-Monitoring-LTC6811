#include "pec15.h"

#define PEC15_POLY 0x4599

uint16_t pec15_calc(const uint8_t *data, size_t len) {
    uint16_t remainder = 16; /* Initial seed: 0x0010 (15-bit value) */

    for (size_t i = 0; i < len; i++) {
        remainder ^= ((uint16_t)data[i] << 7); /* Align byte to top of 15-bit remainder */
        for (uint8_t bit = 8; bit > 0; bit--) {
            if (remainder & 0x4000) { /* Check bit 14 (MSB of 15-bit remainder) */
                remainder = ((remainder << 1) ^ PEC15_POLY) & 0x7FFF;
            } else {
                remainder = (remainder << 1) & 0x7FFF;
            }
        }
    }
    /* Shift 15-bit remainder left by 1 bit to form 16-bit PEC (LSB = 0) */
    return (remainder << 1) & 0xFFFF;
}

int pec15_verify(const uint8_t *data_with_pec, size_t total_len) {
    if (total_len < 3) return 0;

    size_t payload_len = total_len - 2;
    uint16_t expected_pec = pec15_calc(data_with_pec, payload_len);
    uint16_t received_pec = ((uint16_t)data_with_pec[payload_len] << 8) |
                             data_with_pec[payload_len + 1];

    return (expected_pec == received_pec);
}
