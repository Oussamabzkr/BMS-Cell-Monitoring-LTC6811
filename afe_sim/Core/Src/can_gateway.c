#include "can_gateway.h"
#include "can_timing.h"
#include "main.h"
#include "spi_slave.h"
#include <stdio.h>
#include <string.h>

#define CAN_BITRATE   500000U
#define RXQ_SIZE      16            /* power of two */

typedef struct { uint16_t id; uint8_t dlc; uint8_t data[8]; } rx_msg_t;

static volatile rx_msg_t rxq[RXQ_SIZE];
static volatile uint8_t  q_head = 0, q_tail = 0;

volatile uint32_t can_rx_counter  = 0;
volatile uint32_t can_rx_overflow = 0;
volatile uint32_t uart_rx_overrun = 0;

/* UART RX ring (bytes from the PC) */
#define URX_SIZE 128
static volatile uint8_t urx[URX_SIZE];
static volatile uint8_t urx_head = 0, urx_tail = 0;

extern UART_HandleTypeDef huart1;

void UART1_SendString(const char *str) {
    HAL_UART_Transmit(&huart1, (uint8_t *)str, strlen(str), 100);
}

void CAN_Gateway_Init(void)
{
    CAN_Timing_t t;
    uint32_t timeout;

    /* If the timing cannot be computed, stay silent rather than run at a wrong rate */
    if (CAN_CalcTiming(HAL_RCC_GetPCLK1Freq(), CAN_BITRATE, &t) != 0) return;

    /* USB and CAN share PA11/PA12 on the F103: make sure USB is off */
    RCC->APB1RSTR |=  RCC_APB1RSTR_USBRST;
    RCC->APB1RSTR &= ~RCC_APB1RSTR_USBRST;

    RCC->APB2ENR |= RCC_APB2ENR_IOPAEN | RCC_APB2ENR_AFIOEN;
    RCC->APB1ENR |= RCC_APB1ENR_CAN1EN;
    AFIO->MAPR   &= ~AFIO_MAPR_CAN_REMAP;               /* PA11 RX, PA12 TX */

    /* PA11 input with pull-up, PA12 alternate push-pull 50 MHz */
    GPIOA->CRH &= ~((0xFU << 12) | (0xFU << 16));
    GPIOA->CRH |=  ((0x8U << 12) | (0xBU << 16));
    GPIOA->ODR |=  (1U << 11);

    CAN1->MCR &= ~CAN_MCR_SLEEP;
    CAN1->MCR |=  CAN_MCR_INRQ;
    timeout = 100000;
    while (!(CAN1->MSR & CAN_MSR_INAK) && --timeout);

    CAN1->MCR |=  CAN_MCR_ABOM;
    CAN1->BTR  = ((uint32_t)(t.sjw - 1) << CAN_BTR_SJW_Pos) |
                 ((uint32_t)(t.bs2 - 1) << CAN_BTR_TS2_Pos) |
                 ((uint32_t)(t.bs1 - 1) << CAN_BTR_TS1_Pos) |
                 ((uint32_t)(t.brp - 1) << CAN_BTR_BRP_Pos);
    /* To listen without ever driving the bus (no ACK from this node), add: CAN1->BTR |= CAN_BTR_SILM;
     * Leave it OFF for A8: the F407 needs this node to ACK its frames. */

    CAN1->MCR &= ~CAN_MCR_INRQ;
    timeout = 100000;
    while ((CAN1->MSR & CAN_MSR_INAK) && --timeout);

    CAN1->FMR  |=  CAN_FMR_FINIT;
    CAN1->FA1R &= ~1U;
    CAN1->FS1R |=  1U;
    CAN1->FM1R &= ~1U;
    CAN1->sFilterRegister[0].FR1 = 0;
    CAN1->sFilterRegister[0].FR2 = 0;
    CAN1->FFA1R &= ~1U;
    CAN1->FA1R |=  1U;
    CAN1->FMR  &= ~CAN_FMR_FINIT;

    CAN1->IER |= CAN_IER_FMPIE0 | CAN_IER_FOVIE0;
    NVIC_SetPriority(USB_LP_CAN1_RX0_IRQn, 1);
    NVIC_EnableIRQ(USB_LP_CAN1_RX0_IRQn);
}

/* Call after the UART is initialised (done inside CAN_Gateway_Init callers via Poll). */
static void uart_rx_enable(void)
{
    USART1->CR1 |= USART_CR1_RXNEIE;
    NVIC_SetPriority(USART1_IRQn, 2);
    NVIC_EnableIRQ(USART1_IRQn);
}

void USART1_IRQHandler(void)
{
    uint32_t sr = USART1->SR;
    if (sr & (USART_SR_RXNE | USART_SR_ORE)) {
        uint8_t b = (uint8_t)USART1->DR;            /* reading DR clears RXNE/ORE */
        uint8_t next = (uint8_t)((urx_head + 1) % URX_SIZE);
        if (next == urx_tail) { uart_rx_overrun++; return; }
        urx[urx_head] = b;
        urx_head = next;
    }
}

int CAN_Gateway_Send(uint16_t id, uint8_t dlc, const uint8_t *data)
{
    uint32_t tsr = CAN1->TSR;
    if (!(tsr & (CAN_TSR_TME0 | CAN_TSR_TME1 | CAN_TSR_TME2))) return -1;
    uint32_t mb = (tsr & CAN_TSR_CODE) >> CAN_TSR_CODE_Pos;
    uint8_t d[8] = {0};
    for (int i = 0; i < dlc && i < 8; i++) d[i] = data[i];
    CAN1->sTxMailBox[mb].TIR  = ((uint32_t)id << 21);
    CAN1->sTxMailBox[mb].TDTR = dlc & 0x0F;
    CAN1->sTxMailBox[mb].TDLR = ((uint32_t)d[3] << 24) | ((uint32_t)d[2] << 16) | ((uint32_t)d[1] << 8) | d[0];
    CAN1->sTxMailBox[mb].TDHR = ((uint32_t)d[7] << 24) | ((uint32_t)d[6] << 16) | ((uint32_t)d[5] << 8) | d[4];
    CAN1->sTxMailBox[mb].TIR |= CAN_TI0R_TXRQ;
    return 0;
}

static int hexval(char ch)
{
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    return -1;
}

/* One complete slcan line from the PC. Supports what python-can's slcan driver sends:
 *   C, O, Sn, Zn, V, v, N      -> answered with CR (accepted, no change: the bit rate is fixed at 500 k)
 *   tIIILdd..                  -> sent on the CAN bus; id 0x7F0 is ALSO applied locally */
static void slcan_line(const char *s, int n)
{
    if (n == 0) return;
    if (s[0] == 't' && n >= 5) {
        int id = (hexval(s[1]) << 8) | (hexval(s[2]) << 4) | hexval(s[3]);
        int dlc = hexval(s[4]);
        if (id < 0 || dlc < 0 || dlc > 8 || n < 5 + 2 * dlc) { UART1_SendString("\a"); return; }
        uint8_t d[8] = {0};
        for (int i = 0; i < dlc; i++) d[i] = (uint8_t)((hexval(s[5 + 2*i]) << 4) | hexval(s[6 + 2*i]));

        if (id == CTRL_ID_AFE && dlc >= 1) {
            if (d[0] <= AFE_FAULT_OVERVOLT) Set_Fault_Mode((AFE_FaultMode_t)d[0]);
            if (dlc >= 2) AFE_SetProfileHold(d[1]);
        }
        if (CAN_Gateway_Send((uint16_t)id, (uint8_t)dlc, d) == 0) UART1_SendString("z\r");
        else UART1_SendString("\a");
        return;
    }
    if (s[0]=='C' || s[0]=='O' || s[0]=='S' || s[0]=='Z' || s[0]=='V' || s[0]=='v' || s[0]=='N') {
        UART1_SendString("\r");
        return;
    }
    UART1_SendString("\a");
}

static void uart_rx_process(void)
{
    static char line[40];
    static int len = 0;
    while (urx_tail != urx_head) {
        char ch = (char)urx[urx_tail];
        urx_tail = (uint8_t)((urx_tail + 1) % URX_SIZE);
        if (ch == '\r' || ch == '\n') { slcan_line(line, len); len = 0; }
        else if (len < (int)sizeof(line) - 1) line[len++] = ch;
        else len = 0;   /* too long: drop the line */
    }
}

/* ISR: only copy the hardware mailbox into RAM. No UART here. */
void USB_LP_CAN1_RX0_IRQHandler(void)
{
    while (CAN1->RF0R & CAN_RF0R_FMP0) {
        uint8_t next = (uint8_t)((q_head + 1) & (RXQ_SIZE - 1));
        uint32_t rir = CAN1->sFIFOMailBox[0].RIR;
        uint32_t rdt = CAN1->sFIFOMailBox[0].RDTR;
        uint32_t lo  = CAN1->sFIFOMailBox[0].RDLR;
        uint32_t hi  = CAN1->sFIFOMailBox[0].RDHR;
        CAN1->RF0R |= CAN_RF0R_RFOM0;

        can_rx_counter++;
        if (next == q_tail) { can_rx_overflow++; continue; }   /* queue full: count and drop */

        volatile rx_msg_t *m = &rxq[q_head];
        m->id  = (uint16_t)((rir >> 21) & 0x7FF);
        m->dlc = (uint8_t)(rdt & 0x0F);
        for (int i = 0; i < 4; i++) {
            m->data[i]     = (uint8_t)(lo >> (8 * i));
            m->data[i + 4] = (uint8_t)(hi >> (8 * i));
        }
        q_head = next;
    }
    if (CAN1->RF0R & CAN_RF0R_FOVR0) CAN1->RF0R = CAN_RF0R_FOVR0;   /* clear FIFO overrun flag */
}

/* Main loop: format as slcan "tIIILDD..\r" and send. */
void CAN_Gateway_Poll(void)
{
    static int uart_ready = 0;
    if (!uart_ready) { uart_rx_enable(); uart_ready = 1; }
    uart_rx_process();

    while (q_tail != q_head) {
        rx_msg_t m;
        const volatile rx_msg_t *s = &rxq[q_tail];
        m.id = s->id; m.dlc = s->dlc;
        for (int i = 0; i < 8; i++) m.data[i] = s->data[i];
        q_tail = (uint8_t)((q_tail + 1) & (RXQ_SIZE - 1));

        char buf[32];
        int n = snprintf(buf, sizeof(buf), "t%03X%X", (unsigned)m.id, (unsigned)(m.dlc > 8 ? 8 : m.dlc));
        for (int i = 0; i < m.dlc && i < 8; i++) n += snprintf(buf + n, sizeof(buf) - n, "%02X", m.data[i]);
        snprintf(buf + n, sizeof(buf) - n, "\r");
        UART1_SendString(buf);
    }
}
