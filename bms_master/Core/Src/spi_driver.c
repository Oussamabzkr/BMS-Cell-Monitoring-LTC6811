/* Core/Src/spi_driver.c - Mis à jour pour CS sur PB7 */
#include "spi_driver.h"

inline void SPI1_CS_Low(void) {
    GPIOB->BSRR = GPIO_BSRR_BR7; /* Mettre PB7 à L'ÉTAT BAS (sélection esclave) */
}

inline void SPI1_CS_High(void) {
    GPIOB->BSRR = GPIO_BSRR_BS7; /* Mettre PB7 à L'ÉTAT HAUT (repos) */
}

void SPI1_Master_Init(SPI_BaudRate_t baud) {
    /* 1. Activation des horloges GPIOA, GPIOB et SPI1 */
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN;
    RCC->APB2ENR |= RCC_APB2ENR_SPI1EN;

    /* 2. Configuration de PB7 comme Sortie GPIO (Software Chip Select) */
    GPIOB->MODER &= ~(3U << (7 * 2));
    GPIOB->MODER |=  (1U << (7 * 2));  /* Mode Sortie Push-Pull */
    GPIOB->OSPEEDR |= (3U << (7 * 2)); /* Très haute vitesse */
    SPI1_CS_High();                    /* État initial : HAUT (désactivé) */

    /* 3. Configuration de PB3 (SCK), PB4 (MISO), PB5 (MOSI) en Fonction Alternative AF5 */
    GPIOB->MODER &= ~((3U << (3 * 2)) | (3U << (4 * 2)) | (3U << (5 * 2)));
    GPIOB->MODER |=  ((2U << (3 * 2)) | (2U << (4 * 2)) | (2U << (5 * 2))); /* Mode AF */

    GPIOB->OSPEEDR |= ((3U << (3 * 2)) | (3U << (4 * 2)) | (3U << (5 * 2))); /* Vitesse maximale */

    /* Association des broches PB3, PB4, PB5 à AF5 (SPI1) */
    GPIOB->AFR[0] &= ~((0xFU << (3 * 4)) | (0xFU << (4 * 4)) | (0xFU << (5 * 4)));
    GPIOB->AFR[0] |=  ((0x5U << (3 * 4)) | (0x5U << (4 * 4)) | (0x5U << (5 * 4)));

    /* 4. Configuration des registres SPI1 (Mode 3 : CPOL=1, CPHA=1) */
    SPI1->CR1 = 0;
    SPI1->CR1 |= SPI_CR1_MSTR;               /* Master Mode */
    SPI1->CR1 |= SPI_CR1_SSI | SPI_CR1_SSM;   /* Gestion logicielle du CS */
    SPI1->CR1 |= SPI_CR1_CPOL | SPI_CR1_CPHA; /* SPI Mode 3 */
    SPI1->CR1 |= (uint32_t)baud;             /* Prescaler de vitesse */

    /* Activer le périphérique SPI1 */
    SPI1->CR1 |= SPI_CR1_SPE;
}
void SPI1_SetBaudRate(SPI_BaudRate_t baud) {
    SPI1->CR1 &= ~SPI_CR1_SPE;                 /* Disable SPI */
    SPI1->CR1 &= ~SPI_CR1_BR;                  /* Clear prescaler bits */
    SPI1->CR1 |= (uint32_t)baud;              /* Apply new prescaler */
    SPI1->CR1 |= SPI_CR1_SPE;                  /* Re-enable SPI */
}
uint8_t SPI1_TransferByte(uint8_t tx_data) {
    while (!(SPI1->SR & SPI_SR_TXE)); /* Wait until TX buffer empty */
    *(volatile uint8_t *)&SPI1->DR = tx_data;

    while (!(SPI1->SR & SPI_SR_RXNE)); /* Wait until RX byte received */
    return *(volatile uint8_t *)&SPI1->DR;
}
void SPI1_TransferBuffer(const uint8_t *tx_buf, uint8_t *rx_buf, uint16_t length) {
    SPI1_CS_Low();
    for (uint16_t i = 0; i < length; i++) {
        uint8_t out = tx_buf ? tx_buf[i] : 0xFF;
        uint8_t in = SPI1_TransferByte(out);
        if (rx_buf) rx_buf[i] = in;
    }
    SPI1_CS_High();
}
