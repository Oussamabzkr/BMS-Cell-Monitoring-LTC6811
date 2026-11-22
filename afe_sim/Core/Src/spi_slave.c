#include "spi_slave.h"
#include "pec15.h"
#include <string.h>
#include "cell_profile_table.h"

volatile AFE_FaultMode_t current_fault_mode = AFE_FAULT_NONE;
static uint8_t profile_index = 0;
static uint32_t last_profile_tick = 0;

//static uint16_t sim_cells[12] = {
  //  36000, 36100, 36200,  /* Group A */
   // 36300, 36400, 36500,  /* Group B */
   // 36600, 36700, 36800,  /* Group C */
   // 36900, 37000, 37100   /* Group D */
//};

static uint8_t tx_register_buffer[12];
static uint8_t rx_command_buffer[12];
static volatile uint8_t byte_count = 0;

static volatile uint8_t profile_hold = 0xFF;   /* 0xFF = run, else frozen step */

void AFE_SetProfileHold(uint8_t step) {
    if (step < PROFILE_STEPS) { profile_hold = step; profile_index = step; }
    else                      { profile_hold = 0xFF; }
}
uint8_t AFE_GetProfileHold(void) { return profile_hold; }

void AFE_UpdateProfileStep(uint32_t current_tick_ms) {
    if (profile_hold != 0xFF) { last_profile_tick = current_tick_ms; return; }
    /* Advance discharge profile every 3000 ms */
    if (current_tick_ms - last_profile_tick >= 3000) {
        last_profile_tick = current_tick_ms;
        profile_index = (profile_index + 1) % PROFILE_STEPS;
    }
}

void Set_Fault_Mode(AFE_FaultMode_t mode) {
    current_fault_mode = mode;
    if (mode == AFE_FAULT_SILENCE) {
        SPI1->CR1 &= ~SPI_CR1_SPE; /* Mode Silence : Désactiver SPI */
    } else {
        SPI1->CR1 |= SPI_CR1_SPE;  /* Réactiver SPI */
    }
}

void BuildResponseGroup(int group_index) {
    uint8_t data[6];

    if (group_index < 4) {
        for (int i = 0; i < 3; i++) {
            int cell_idx = group_index * 3 + i;
            uint16_t v = DISCHARGE_PROFILE[profile_index][cell_idx];

            /* FAULT INJECTION LOGIC OVERRIDES */
            if (cell_idx == 3) {
                if (current_fault_mode == AFE_FAULT_STUCK_CELL) {
                    v = 36000;
                } else if (current_fault_mode == AFE_FAULT_OPEN_WIRE) {
                    v = 0xFFFF;
                }
            }
            if (cell_idx == 0 && current_fault_mode == AFE_FAULT_OVERVOLT) {
                v = 43000;                      /* 4300 mV */
            }

            data[i * 2]     = (uint8_t)(v & 0xFF);
            data[i * 2 + 1] = (uint8_t)(v >> 8);
        }
    } else {
        /* AUX Group */
        uint16_t temp_gpio = 25000; /* 2.500 V */
        if (current_fault_mode == AFE_FAULT_OVERTEMP) temp_gpio = 42000; /* 4.200 V */
        data[0] = (uint8_t)(temp_gpio & 0xFF); data[1] = (uint8_t)(temp_gpio >> 8);
        data[2] = 0x00; data[3] = 0x00;
        data[4] = 0x00; data[5] = 0x00;
    }

    uint16_t pec = pec15_calc(data, 6);

    if (current_fault_mode == AFE_FAULT_BAD_PEC) {
        pec ^= 0xFFFF;
    }

    memcpy(&tx_register_buffer[4], data, 6);
    tx_register_buffer[10] = (uint8_t)(pec >> 8);
    tx_register_buffer[11] = (uint8_t)(pec & 0xFF);
}

void SPI1_IRQHandler(void) {
    if (current_fault_mode == AFE_FAULT_SILENCE) {
        return;
    }

    if (SPI1->SR & SPI_SR_RXNE) {
        uint8_t rx = *(volatile uint8_t *)&SPI1->DR;
        rx_command_buffer[byte_count] = rx;

        if (byte_count == 1) {
            uint8_t cmd_code = rx_command_buffer[1];
            if (cmd_code == 0x04) BuildResponseGroup(0);      /* RDCVA */
            else if (cmd_code == 0x06) BuildResponseGroup(1); /* RDCVB */
            else if (cmd_code == 0x08) BuildResponseGroup(2); /* RDCVC */
            else if (cmd_code == 0x0A) BuildResponseGroup(3); /* RDCVD */
            else if (cmd_code == 0x0C) BuildResponseGroup(4); /* RDAUXA */
        }

        byte_count++;
        if (byte_count < 12) {
            *(volatile uint8_t *)&SPI1->DR = tx_register_buffer[byte_count];
        } else {
            *(volatile uint8_t *)&SPI1->DR = 0x00;
        }
    }
}

/* Interruption déclenchée quand CS (PA4) passe à l'état HAUT -> Fin de trame SPI */
void EXTI4_IRQHandler(void) {
    if (EXTI->PR & EXTI_PR_PR4) {
        EXTI->PR = EXTI_PR_PR4; /* Clear int flag */
        byte_count = 0;         /* Réinitialisation propre pour la trame suivante */
    }
}

void SPI1_Slave_Init(void) {
    /* 1. Horloges GPIOA, AFIO et SPI1 */
    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN | RCC_APB2ENR_SPI1EN;

    /* 2. Configuration des broches GPIOA */
    GPIOA->CRL &= ~((0xFU << (4 * 4)) | (0xFU << (5 * 4)) | (0xFU << (6 * 4)) | (0xFU << (7 * 4)));
    GPIOA->CRL |=  ((0x4U << (4 * 4)) | (0x4U << (5 * 4)) | (0xBU << (6 * 4)) | (0x4U << (7 * 4)));

    /* 3. Configuration SPI1 (Mode 3) */
    SPI1->CR1 = 0;
    SPI1->CR1 |= SPI_CR1_CPOL | SPI_CR1_CPHA;

    *(volatile uint8_t *)&SPI1->DR = 0x00;

    /* 4. Configuration Interruption EXTI4 sur PA4 (Front Montant CS) pour réinitialiser le compteur */
    AFIO->EXTICR[1] &= ~(0xFU << 0); /* PA4 vers EXTI4 */
    EXTI->IMR |= EXTI_IMR_MR4;       /* Activer masque EXTI4 */
    EXTI->RTSR |= EXTI_RTSR_TR4;     /* Trigger sur Front Montant (CS High) */
    NVIC_EnableIRQ(EXTI4_IRQn);

    /* Activer interruption SPI RXNE et le périphérique */
    SPI1->CR2 |= SPI_CR2_RXNEIE;
    SPI1->CR1 |= SPI_CR1_SPE;

    NVIC_EnableIRQ(SPI1_IRQn);
}
#if 0
void SPI1_IRQHandler(void) {
    if (SPI1->SR & SPI_SR_RXNE) {
        /* Lecture de l'octet envoyé par le Master */
        uint8_t rx_data = *(volatile uint8_t *)&SPI1->DR;

        /* Écriture immédiate dans DR pour l'écho du prochain octet */
        *(volatile uint8_t *)&SPI1->DR = rx_data;
    }
}
#endif
