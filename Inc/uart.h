#ifndef UART_H_
#define UART_H_

#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "systeminit.h"

/* Default baud rate */
#define UART1_BAUDRATE      9600UL

/* Function Prototypes */
void UART1_Init(uint32_t baudrate);
bool UART1_SendByte(uint8_t byte);
uint16_t UART1_SendString(const char *str);
uint16_t UART1_SendBuffer(const uint8_t *buf, uint16_t len);
bool UART1_ReadByte(uint8_t *byte);
uint16_t UART1_Available(void);
void UART1_FlushRX(void);

#endif /* UART_H_ */

