#ifndef SPI_DRIVER_H
#define SPI_DRIVER_H

#include "stm32f4xx.h"
#include <stdint.h>

/* Baud rate prescaler configuration for APB2 = 84 MHz */
typedef enum {
    SPI_BAUD_250KHZ = (7 << SPI_CR1_BR_Pos), /* 84 MHz / 256 = 328 kHz (~250 kHz target) */
    SPI_BAUD_1MHZ   = (5 << SPI_CR1_BR_Pos)  /* 84 MHz / 64  = 1.31 MHz (~1 MHz target)   */
} SPI_BaudRate_t;

void SPI1_Master_Init(SPI_BaudRate_t baud);
void SPI1_SetBaudRate(SPI_BaudRate_t baud);
void SPI1_CS_Low(void);
void SPI1_CS_High(void);
uint8_t SPI1_TransferByte(uint8_t tx_data);
void SPI1_TransferBuffer(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t length);

#endif
