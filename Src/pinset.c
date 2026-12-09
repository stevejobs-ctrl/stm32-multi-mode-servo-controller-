#include "pinset.h"

/**
 * @brief  Master GPIO initialization entry point for all hardware peripherals.
 *
 * Complete Pin Map (STM32F411CEUx):
 *   PA0  -> Servo PWM (TIM2_CH1, AF1)
 *   PA1  -> LCD RS
 *   PA2  -> LCD EN
 *   PA3  -> OK Button (Input + Internal Pull-Up, active-low to GND)
 *   PA4..PA7 -> LCD Data D4..D7 (RW tied to GND)
 *   PA9  -> USART1 TX (AF7)
 *   PA10 -> USART1 RX (AF7)
 *   PB0  -> NEXT Button (Input + Internal Pull-Up, active-low to GND)
 *   PB1  -> Potentiometer Wiper (Analog Input, ADC1_IN9)
 *   PB9  -> IR Receiver Data (EXTI9 Falling-Edge, 5V-tolerant floating)
 */
void Pinset_InitAll(void)
{
    Pinset_LCD_Init();
    Pinset_Buttons_Init();
    Pinset_ServoPWM_Init();
    Pinset_PotADC_Init();
    Pinset_USART1_Init();
    Pinset_IR_Init();
}

/**
 * @brief  Configures 16x2 LCD control (PA1, PA2) and data (PA4..PA7) pins.
 */
void Pinset_LCD_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    uint32_t moder_mask = (3UL << GPIO_MODER_MODER1_Pos)
                        | (3UL << GPIO_MODER_MODER2_Pos)
                        | (0xFFUL << GPIO_MODER_MODER4_Pos);

    uint32_t moder_val  = (1UL << GPIO_MODER_MODER1_Pos)
                        | (1UL << GPIO_MODER_MODER2_Pos)
                        | (0x55UL << GPIO_MODER_MODER4_Pos);

    GPIOA->MODER   &= ~moder_mask;
    GPIOA->MODER   |=  moder_val;
    GPIOA->OTYPER  &= ~((1UL << 1U) | (1UL << 2U) | (0xFUL << 4U));
    GPIOA->OSPEEDR &= ~moder_mask;
    GPIOA->PUPDR   &= ~moder_mask;

    /* Ensure RS (PA1) and EN (PA2) start LOW */
    GPIOA->BSRR = (1UL << (1U + 16U)) | (1UL << (2U + 16U));
}

/**
 * @brief  Configures PB0 (NEXT) and PA3 (OK) push buttons with Internal Pull-Ups.
 */
void Pinset_Buttons_Init(void)
{
    RCC->AHB1ENR |= (RCC_AHB1ENR_GPIOAEN | RCC_AHB1ENR_GPIOBEN);

    /* PB0 -> Digital Input (00) + Internal Pull-Up (01) */
    GPIOB->MODER &= ~(3UL << GPIO_MODER_MODER0_Pos);
    GPIOB->PUPDR &= ~(3UL << GPIO_PUPDR_PUPD0_Pos);
    GPIOB->PUPDR |=  (1UL << GPIO_PUPDR_PUPD0_Pos);

    /* PA3 -> Digital Input (00) + Internal Pull-Up (01) */
    GPIOA->MODER &= ~(3UL << GPIO_MODER_MODER3_Pos);
    GPIOA->PUPDR &= ~(3UL << GPIO_PUPDR_PUPD3_Pos);
    GPIOA->PUPDR |=  (1UL << GPIO_PUPDR_PUPD3_Pos);
}

/**
 * @brief  Configures PA0 as Alternate Function 1 (TIM2_CH1) for Servo PWM.
 */
void Pinset_ServoPWM_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    GPIOA->MODER   &= ~(3UL << GPIO_MODER_MODER0_Pos);
    GPIOA->MODER   |=  (2UL << GPIO_MODER_MODER0_Pos);  /* Alternate Function */
    GPIOA->OTYPER  &= ~(1UL << GPIO_OTYPER_OT0_Pos);    /* Push-Pull */
    GPIOA->OSPEEDR |=  (2UL << GPIO_OSPEEDR_OSPEED0_Pos);
    GPIOA->PUPDR   &= ~(3UL << GPIO_PUPDR_PUPD0_Pos);
    GPIOA->AFR[0]  &= ~(0xFUL << GPIO_AFRL_AFSEL0_Pos);
    GPIOA->AFR[0]  |=  (1UL   << GPIO_AFRL_AFSEL0_Pos); /* AF1 = TIM2_CH1 */
}

/**
 * @brief  Configures PB1 as Analog Input (ADC1_IN9) for the Potentiometer.
 */
void Pinset_PotADC_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;

    GPIOB->MODER &= ~(3UL << GPIO_MODER_MODER1_Pos);
    GPIOB->MODER |=  (3UL << GPIO_MODER_MODER1_Pos);    /* Analog Mode (0b11) */
    GPIOB->PUPDR &= ~(3UL << GPIO_PUPDR_PUPD1_Pos);     /* No Pull-Up/Down */
}

/**
 * @brief  Configures PA9 (TX) and PA10 (RX) for USART1 (AF7).
 */
void Pinset_USART1_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN;

    GPIOA->MODER   &= ~((3UL << GPIO_MODER_MODER9_Pos) | (3UL << GPIO_MODER_MODER10_Pos));
    GPIOA->MODER   |=  ((2UL << GPIO_MODER_MODER9_Pos) | (2UL << GPIO_MODER_MODER10_Pos));
    GPIOA->OTYPER  &= ~((1UL << GPIO_OTYPER_OT9_Pos)   | (1UL << GPIO_OTYPER_OT10_Pos));
    GPIOA->OSPEEDR |=  ((2UL << GPIO_OSPEEDR_OSPEED9_Pos) | (2UL << GPIO_OSPEEDR_OSPEED10_Pos));

    /* Pull-up on PA10 (RX) prevents floating noise when USB-TTL is unplugged */
    GPIOA->PUPDR   &= ~((3UL << GPIO_PUPDR_PUPD9_Pos) | (3UL << GPIO_PUPDR_PUPD10_Pos));
    GPIOA->PUPDR   |=  (1UL << GPIO_PUPDR_PUPD10_Pos);

    GPIOA->AFR[1]  &= ~((0xFUL << GPIO_AFRH_AFSEL9_Pos) | (0xFUL << GPIO_AFRH_AFSEL10_Pos));
    GPIOA->AFR[1]  |=  ((7UL   << GPIO_AFRH_AFSEL9_Pos) | (7UL   << GPIO_AFRH_AFSEL10_Pos));
}

/**
 * @brief  Configures PB9 as EXTI Line 9 falling-edge interrupt input for IR receiver.
 */
void Pinset_IR_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOBEN;
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;

    /* Digital Input, Floating (preserves 5V tolerance if powered at 5V) */
    GPIOB->MODER &= ~(3UL << GPIO_MODER_MODER9_Pos);
    GPIOB->PUPDR &= ~(3UL << GPIO_PUPDR_PUPD9_Pos);

    /* Map PB9 to EXTI Line 9 */
    SYSCFG->EXTICR[2] &= ~SYSCFG_EXTICR3_EXTI9;
    SYSCFG->EXTICR[2] |=  SYSCFG_EXTICR3_EXTI9_PB;

    EXTI->PR    = EXTI_PR_PR9;
    EXTI->FTSR |= EXTI_FTSR_TR9;    /* Falling-edge trigger */
    EXTI->RTSR &= ~EXTI_RTSR_TR9;
    EXTI->IMR  |= EXTI_IMR_IM9;     /* Unmask EXTI9 */

    NVIC_SetPriority(EXTI9_5_IRQn, 1U);
    NVIC_EnableIRQ(EXTI9_5_IRQn);
}
