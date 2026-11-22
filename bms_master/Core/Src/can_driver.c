#include "can_driver.h"
#include "can_timing.h"
#include "main.h"

static uint32_t g_tx_dropped = 0;
static uint32_t g_actual_bitrate = 0;

int CAN1_Init(CAN_Mode_t mode)
{
    uint32_t timeout;
    CAN_Timing_t t;

    /* Bit timing from the real peripheral clock */
    uint32_t pclk1 = HAL_RCC_GetPCLK1Freq();
    if (CAN_CalcTiming(pclk1, CAN_BITRATE, &t) != 0) return -1;
    g_actual_bitrate = pclk1 / ((uint32_t)t.brp * t.tq);

    /* Clocks */
    RCC->APB1ENR |= RCC_APB1ENR_CAN1EN;
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

    /* PB8 = CAN1_RX, PB9 = CAN1_TX, AF9 */
    GPIOB->MODER   &= ~((3U << 16) | (3U << 18));
    GPIOB->MODER   |=  ((2U << 16) | (2U << 18));
    GPIOB->OSPEEDR |=  ((3U << 16) | (3U << 18));
    GPIOB->PUPDR   &= ~((3U << 16) | (3U << 18));
    GPIOB->PUPDR   |=  (1U << 16);                 /* pull-up on RX */
    GPIOB->AFR[1]  &= ~((0xFU << 0) | (0xFU << 4));
    GPIOB->AFR[1]  |=  ((9U << 0) | (9U << 4));

    /* Leave sleep, request init mode */
    CAN1->MCR &= ~CAN_MCR_SLEEP;
    CAN1->MCR |=  CAN_MCR_INRQ;
    timeout = 100000;
    while (!(CAN1->MSR & CAN_MSR_INAK)) { if (--timeout == 0) return -1; }

    /* ABOM: auto bus-off recovery, TXFP: send in request order, NART off: retransmit */
    CAN1->MCR |=  (CAN_MCR_ABOM | CAN_MCR_TXFP);
    CAN1->MCR &= ~(CAN_MCR_TTCM | CAN_MCR_NART | CAN_MCR_RFLM | CAN_MCR_AWUM);

    CAN1->BTR = ((uint32_t)(t.sjw - 1) << CAN_BTR_SJW_Pos) |
                ((uint32_t)(t.bs2 - 1) << CAN_BTR_TS2_Pos) |
                ((uint32_t)(t.bs1 - 1) << CAN_BTR_TS1_Pos) |
                ((uint32_t)(t.brp - 1) << CAN_BTR_BRP_Pos);
    if (mode == CAN_MODE_LOOPBACK) CAN1->BTR |= CAN_BTR_LBKM;
    if (mode == CAN_MODE_SILENT)   CAN1->BTR |= CAN_BTR_SILM;

    /* Leave init mode */
    CAN1->MCR &= ~CAN_MCR_INRQ;
    timeout = 100000;
    while (CAN1->MSR & CAN_MSR_INAK) { if (--timeout == 0) return -1; }

    /* Filter bank 0: accept everything into FIFO0 */
    CAN1->FMR  |=  CAN_FMR_FINIT;
    CAN1->FA1R &= ~1U;
    CAN1->FS1R |=  1U;            /* 32-bit scale */
    CAN1->FM1R &= ~1U;            /* mask mode    */
    CAN1->sFilterRegister[0].FR1 = 0;
    CAN1->sFilterRegister[0].FR2 = 0;
    CAN1->FFA1R &= ~1U;           /* FIFO0 */
    CAN1->FA1R |=  1U;
    CAN1->FMR  &= ~CAN_FMR_FINIT;

    return 0;
}

int CAN1_Transmit(const CAN_Frame_t *f)
{
    if (f == 0 || f->dlc > 8 || f->id > 0x7FF) return -2;

    /* Wait (bounded) until at least one mailbox is empty. Never abort. */
    uint32_t timeout = 20000;
    while (!(CAN1->TSR & (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2))) {
        if (--timeout == 0) { g_tx_dropped++; return -1; }
    }

    uint32_t mb = (CAN1->TSR & CAN_TSR_CODE) >> CAN_TSR_CODE_Pos;   /* an empty mailbox */

    CAN1->sTxMailBox[mb].TIR  = (f->id << 21);                       /* data frame, standard id */
    CAN1->sTxMailBox[mb].TDTR = f->dlc & 0x0F;
    CAN1->sTxMailBox[mb].TDLR = ((uint32_t)f->data[3] << 24) | ((uint32_t)f->data[2] << 16) |
                                ((uint32_t)f->data[1] << 8)  |  (uint32_t)f->data[0];
    CAN1->sTxMailBox[mb].TDHR = ((uint32_t)f->data[7] << 24) | ((uint32_t)f->data[6] << 16) |
                                ((uint32_t)f->data[5] << 8)  |  (uint32_t)f->data[4];
    CAN1->sTxMailBox[mb].TIR |= CAN_TI0R_TXRQ;
    return 0;
}

int CAN1_Receive(CAN_Frame_t *f)
{
    if ((CAN1->RF0R & CAN_RF0R_FMP0) == 0) return 0;

    uint32_t rir = CAN1->sFIFOMailBox[0].RIR;
    uint32_t rdt = CAN1->sFIFOMailBox[0].RDTR;
    uint32_t lo  = CAN1->sFIFOMailBox[0].RDLR;
    uint32_t hi  = CAN1->sFIFOMailBox[0].RDHR;

    f->id  = (rir >> 21) & 0x7FF;
    f->dlc = rdt & 0x0F;
    for (int i = 0; i < 4; i++) {
        f->data[i]     = (uint8_t)(lo >> (8 * i));
        f->data[i + 4] = (uint8_t)(hi >> (8 * i));
    }
    CAN1->RF0R |= CAN_RF0R_RFOM0;       /* release */
    return 1;
}

int CAN1_SelfTestLoopback(void)
{
    CAN_Frame_t tx = { .id = 0x123, .dlc = 8, .data = {1,2,3,4,5,6,7,8} };
    CAN_Frame_t rx;

    if (CAN1_Init(CAN_MODE_LOOPBACK) != 0) return -1;
    if (CAN1_Transmit(&tx) != 0) return -2;

    uint32_t timeout = 200000;
    while (!CAN1_Receive(&rx)) { if (--timeout == 0) return -3; }

    if (rx.id != tx.id || rx.dlc != tx.dlc) return -4;
    for (int i = 0; i < 8; i++) if (rx.data[i] != tx.data[i]) return -5;
    return 0;
}

void CAN1_GetDiag(CAN_Diag_t *d)
{
    uint32_t esr = CAN1->ESR;
    d->tec = (uint8_t)((esr >> 16) & 0xFF);
    d->rec = (uint8_t)((esr >> 24) & 0xFF);
    d->lec = (uint8_t)((esr >> 4) & 0x7);
    d->bus_off     = (esr & CAN_ESR_BOFF) ? 1 : 0;
    d->err_passive = (esr & CAN_ESR_EPVF) ? 1 : 0;
    d->tx_dropped  = g_tx_dropped;
}

uint32_t CAN1_GetBitrateActual(void) { return g_actual_bitrate; }
