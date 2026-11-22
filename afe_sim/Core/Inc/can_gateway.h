#ifndef CAN_GATEWAY_H
#define CAN_GATEWAY_H

#include "stm32f1xx.h"
#include <stdint.h>

void CAN_Gateway_Init(void);
void CAN_Gateway_Poll(void);        /* call from the main loop as often as possible */
int  CAN_Gateway_Send(uint16_t id, uint8_t dlc, const uint8_t *data);  /* 0 ok, -1 no mailbox */
void UART1_SendString(const char *str);
void USB_LP_CAN1_RX0_IRQHandler(void);
void USART1_IRQHandler(void);

extern volatile uint32_t can_rx_counter;
extern volatile uint32_t can_rx_overflow;
extern volatile uint32_t uart_rx_overrun;

/* Control frame handled locally by this node (it is the AFE simulator):
 *   0x7F0  data[0] = AFE fault mode 0..6, data[1] = profile hold step 0..9 or 0xFF = run */
#define CTRL_ID_AFE   0x7F0

#endif
