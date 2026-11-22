#include "ltc6811.h"
#include "spi_driver.h"
#include "pec15.h"
#include "main.h"
#include <string.h>

/* LTC6811 Command Definitions */
static const uint8_t CMD_ADCV[2]   = {0x03, 0x70};
static const uint8_t CMD_RDCVA[2]  = {0x00, 0x04};
static const uint8_t CMD_RDCVB[2]  = {0x00, 0x06};
static const uint8_t CMD_RDCVC[2]  = {0x00, 0x08};
static const uint8_t CMD_RDCVD[2]  = {0x00, 0x0A};
static const uint8_t CMD_RDAUXA[2] = {0x00, 0x0C};

void LTC6811_Init(void) {
    SPI1_Master_Init(SPI_BAUD_250KHZ);
}

void LTC6811_Wakeup(void) {
    /* Send a dummy byte with CS low to wake LTC6811 core from sleep */
    SPI1_CS_Low();
    HAL_Delay(1);
    SPI1_CS_High();
    HAL_Delay(2);
}

static int LTC6811_SendCommand(const uint8_t cmd[2]) {
    uint8_t tx_buf[4];
    uint16_t pec = pec15_calc(cmd, 2);

    tx_buf[0] = cmd[0];
    tx_buf[1] = cmd[1];
    tx_buf[2] = (uint8_t)(pec >> 8);
    tx_buf[3] = (uint8_t)(pec & 0xFF);

    SPI1_CS_Low();
    SPI1_TransferBuffer(tx_buf, NULL, 4);
    SPI1_CS_High();
    return LTC6811_OK;
}

int LTC6811_StartCellADC(void) {
    LTC6811_Wakeup();
    return LTC6811_SendCommand(CMD_ADCV);
}

static int LTC6811_ReadRegisterGroup(const uint8_t cmd[2], uint8_t rx_data[8]) {
    uint8_t tx_buf[12] = {0};
    uint16_t pec = pec15_calc(cmd, 2);

    tx_buf[0] = cmd[0];
    tx_buf[1] = cmd[1];
    tx_buf[2] = (uint8_t)(pec >> 8);
    tx_buf[3] = (uint8_t)(pec & 0xFF);

    SPI1_CS_Low();
    /* Send 4-byte command + 8 dummy bytes to read response (6 data + 2 PEC) */
    SPI1_TransferBuffer(tx_buf, tx_buf, 12);
    SPI1_CS_High();

    /* Response payload starts at offset 4 */
    memcpy(rx_data, &tx_buf[4], 8);

    /* Validate PEC15 on received data */
    if (!pec15_verify(rx_data, 8)) {
        return LTC6811_PEC_ERROR;
    }
    return LTC6811_OK;
}

int LTC6811_ReadAllCells(LTC6811_PackData_t *pack) {
    uint8_t rx_buf[8];
    const uint8_t *cmds[4] = {CMD_RDCVA, CMD_RDCVB, CMD_RDCVC, CMD_RDCVD};

    for (int group = 0; group < 4; group++) {
        if (LTC6811_ReadRegisterGroup(cmds[group], rx_buf) != LTC6811_OK) {
            pack->pec_error_count++;
            return LTC6811_PEC_ERROR;
        }

        /* Extract 3 cell voltages (2 bytes per cell, Little-Endian) */
        for (int c = 0; c < 3; c++) {
            int cell_idx = group * 3 + c;
            uint16_t raw = (uint16_t)rx_buf[c * 2] | ((uint16_t)rx_buf[c * 2 + 1] << 8);
            pack->cell_voltage_raw[cell_idx] = raw;
            /* 1 LSB = 100 uV -> Multiply by 100 and divide by 1000 to get mV */
            pack->cell_voltage_mv[cell_idx] = (uint32_t)raw / 10;
        }
    }
    return LTC6811_OK;
}

int LTC6811_ReadAux(LTC6811_PackData_t *pack) {
    uint8_t rx_buf[8];
    if (LTC6811_ReadRegisterGroup(CMD_RDAUXA, rx_buf) != LTC6811_OK) {
        pack->pec_error_count++;
        return LTC6811_PEC_ERROR;
    }

    for (int i = 0; i < 3; i++) {
        uint16_t raw = (uint16_t)rx_buf[i * 2] | ((uint16_t)rx_buf[i * 2 + 1] << 8);
        pack->gpio_raw[i] = raw;
        pack->gpio_mv[i]  = (uint32_t)raw / 10;
    }
    return LTC6811_OK;
}
