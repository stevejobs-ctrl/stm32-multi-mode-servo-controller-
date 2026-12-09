#include "adc_pot.h"
#include "systeminit.h"
#include <stdbool.h>

/**
 * @brief  Configures ADC1 Channel 9 (PB1) for 12-bit single-conversion polling.
 */
void ADC_Pot_Init(void)
{
    /* 1. Enable ADC1 peripheral clock on APB2 (96 MHz) */
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    /* 2. Set ADC Prescaler to /4: 96 MHz / 4 = 24 MHz (within 30 MHz max spec) */
    ADC->CCR &= ~ADC_CCR_ADCPRE;
    ADC->CCR |=  (1UL << ADC_CCR_ADCPRE_Pos);

    /* 3. 12-bit resolution (00), right-aligned data, single conversion mode */
    ADC1->CR1 &= ~ADC_CR1_RES;
    ADC1->CR2 &= ~(ADC_CR2_ALIGN | ADC_CR2_CONT);

    /* 4. Set Sample Time for Channel 9 (PB1) to 84 cycles (0b100) for stable wiper reads */
    ADC1->SMPR2 &= ~ADC_SMPR2_SMP9;
    ADC1->SMPR2 |=  (4UL << ADC_SMPR2_SMP9_Pos);

    /* 5. Regular Sequence Length = 1 conversion (L = 0), 1st conversion = Channel 9 (PB1) */
    ADC1->SQR1 &= ~ADC_SQR1_L;
    ADC1->SQR3 &= ~ADC_SQR3_SQ1;
    ADC1->SQR3 |=  (9UL << ADC_SQR3_SQ1_Pos);

    /* 6. Power ON ADC1 and allow internal analog stabilization */
    ADC1->CR2 |= ADC_CR2_ADON;
    delay_us(15);
}

/**
 * @brief  Triggers a single 12-bit conversion on PB1 (ADC1_IN9).
 */
uint16_t ADC_Pot_ReadRaw(void)
{
    ADC1->CR2 |= ADC_CR2_SWSTART;
    while ((ADC1->SR & ADC_SR_EOC) == 0U) { }
    return (uint16_t)(ADC1->DR & 0x0FFFU);
}

/**
 * @brief  Reads 16x oversampled ADC value smoothed with an Exponential Moving Average.
 */
uint16_t ADC_Pot_ReadFiltered(void)
{
    static uint32_t ema_adc     = 0U;
    static bool     initialized = false;
    uint32_t        sum         = 0U;

    for (uint8_t i = 0U; i < ADC_OVERSAMPLE_COUNT; i++)
    {
        sum += ADC_Pot_ReadRaw();
    }

    uint32_t avg = (sum + (ADC_OVERSAMPLE_COUNT / 2U)) / ADC_OVERSAMPLE_COUNT;

    if (!initialized)
    {
        ema_adc     = avg;
        initialized = true;
    }
    else
    {
        /* EMA filter (alpha = 1/8) */
        ema_adc = (avg + (ema_adc * 7U)) / 8U;
    }

    return (uint16_t)ema_adc;
}

/**
 * @brief  Converts the filtered potentiometer reading directly into 0..180 degrees.
 */
uint8_t ADC_Pot_ReadAngle(void)
{
    uint32_t adc = ADC_Pot_ReadFiltered();
    if (adc > ADC_MAX_COUNTS)
    {
        adc = ADC_MAX_COUNTS;
    }
    return (uint8_t)(((adc * 180U) + (ADC_MAX_COUNTS / 2U)) / ADC_MAX_COUNTS);
}
