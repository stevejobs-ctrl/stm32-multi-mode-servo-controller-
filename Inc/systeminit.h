#ifndef SYSTEMINIT_H_
#define SYSTEMINIT_H_

#include <stdint.h>
#include "stm32f411xe.h"

/* System Clock Frequencies (Hz) */
#define HSE_CLOCK_HZ        8000000UL   /* 8 MHz external crystal */
#define SYSCLK_FREQ_HZ      96000000UL  /* 96 MHz system clock */
#define AHB_CLOCK_HZ        96000000UL  /* 96 MHz HCLK */
#define APB1_CLOCK_HZ       48000000UL  /* 48 MHz PCLK1 (Timers on APB1 run at 96 MHz) */
#define APB2_CLOCK_HZ       96000000UL  /* 96 MHz PCLK2 */

/* Function Prototypes */
void SystemInit(void);
void SysTick_Init(void);
uint32_t millis(void);
void delay_ms(uint32_t ms);
void delay_us(uint32_t us);

#endif /* SYSTEMINIT_H_ */
