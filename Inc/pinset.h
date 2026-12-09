#ifndef PINSET_H_
#define PINSET_H_

#include "stm32f411xe.h"

/* Function Prototypes */
void Pinset_InitAll(void);
void Pinset_LCD_Init(void);
void Pinset_Buttons_Init(void);
void Pinset_ServoPWM_Init(void);
void Pinset_PotADC_Init(void);
void Pinset_USART1_Init(void);
void Pinset_IR_Init(void);

#endif /* PINSET_H_ */
