#ifndef ADC_POT_H_
#define ADC_POT_H_

#include <stdint.h>
#include "stm32f411xe.h"

#define ADC_MAX_COUNTS          4095U   /* 12-bit ADC full-scale value */
#define ADC_OVERSAMPLE_COUNT    16U     /* 16x hardware burst averaging */

/* Function Prototypes */
void ADC_Pot_Init(void);
uint16_t ADC_Pot_ReadRaw(void);
uint16_t ADC_Pot_ReadFiltered(void);
uint8_t ADC_Pot_ReadAngle(void);

#endif /* ADC_POT_H_ */
