#include "servo.h"
#include "systeminit.h"

static uint8_t  current_angle    = SERVO_CENTER_ANGLE;
static uint16_t current_pulse_us = 1500U;

/**
 * @brief  Configures TIM2_CH1 (PA0) for 50 Hz (20 ms) PWM at 1 us resolution.
 *         APB1 Timer Clock = 96 MHz -> PSC = 95 -> 1 MHz tick (1 us per count).
 *         ARR = 19999 -> 20,000 us period = 50 Hz.
 */
void Servo_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;

    TIM2->CR1  &= ~TIM_CR1_CEN;
    TIM2->SMCR &= ~TIM_SMCR_SMS;            /* Internal clock source */
    TIM2->PSC   = ((APB1_CLOCK_HZ * 2UL) / 1000000UL) - 1UL; /* 95 -> 1 MHz */
    TIM2->ARR   = 19999UL;                  /* 20 ms period (50 Hz) */
    TIM2->CNT   = 0UL;

    /* PWM Mode 1 on Channel 1 with Preload Enabled */
    TIM2->CCMR1 &= ~(TIM_CCMR1_OC1M | TIM_CCMR1_CC1S);
    TIM2->CCMR1 |=  (6UL << TIM_CCMR1_OC1M_Pos) | TIM_CCMR1_OC1PE;

    TIM2->CCER  &= ~TIM_CCER_CC1P;          /* Active HIGH polarity */
    TIM2->CCER  |=  TIM_CCER_CC1E;          /* Enable CH1 output on PA0 */
    TIM2->CR1   |=  TIM_CR1_ARPE;           /* Auto-reload preload enable */

    /* Center servo at 90 degrees before starting PWM output */
    Servo_SetAngle(SERVO_CENTER_ANGLE);

    TIM2->EGR   |=  TIM_EGR_UG;             /* Load shadow registers */
    TIM2->CR1   |=  TIM_CR1_CEN;            /* Start TIM2 */
}

/**
 * @brief  Sets the servo position in degrees (0..180).
 */
void Servo_SetAngle(uint8_t angle)
{
    if (angle > SERVO_MAX_ANGLE)
    {
        angle = SERVO_MAX_ANGLE;
    }

    current_angle = angle;

    /* Map 0..180 deg -> SERVO_MIN_PULSE_US..SERVO_MAX_PULSE_US with rounding */
    uint32_t span     = SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US;
    uint16_t pulse_us = (uint16_t)(SERVO_MIN_PULSE_US + (((uint32_t)angle * span + 90U) / 180U));

    Servo_SetPulseUs(pulse_us);
}

/**
 * @brief  Directly sets the PWM high pulse width in microseconds.
 */
void Servo_SetPulseUs(uint16_t pulse_us)
{
    if (pulse_us < SERVO_MIN_PULSE_US)
    {
        pulse_us = SERVO_MIN_PULSE_US;
    }
    else if (pulse_us > SERVO_MAX_PULSE_US)
    {
        pulse_us = SERVO_MAX_PULSE_US;
    }

    current_pulse_us = pulse_us;
    TIM2->CCR1       = pulse_us;
}

uint8_t Servo_GetAngle(void)
{
    return current_angle;
}

uint16_t Servo_GetPulseUs(void)
{
    return current_pulse_us;
}

