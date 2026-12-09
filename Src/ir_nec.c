#include "ir_nec.h"
#include "systeminit.h"

/* NEC Pulse Timing Windows (microseconds, falling-to-falling edge) */
#define NEC_START_MIN_US        12500UL
#define NEC_START_MAX_US        14500UL
#define NEC_REPEAT_MIN_US       10500UL
#define NEC_REPEAT_MAX_US       12000UL
#define NEC_ONE_MIN_US          1800UL
#define NEC_ONE_MAX_US          2700UL
#define NEC_ZERO_MIN_US         800UL
#define NEC_ZERO_MAX_US         1500UL

static volatile uint32_t last_edge_us     = 0U;
static volatile uint32_t raw_frame        = 0U;
static volatile uint8_t  bit_index        = 0U;
static volatile bool     receiving_frame  = false;

static volatile bool     new_press_flag   = false;
static volatile bool     new_repeat_flag  = false;
static volatile uint8_t  last_address     = 0U;
static volatile uint8_t  last_command     = 0U;
static volatile uint16_t repeat_counter   = 0U;
static volatile uint32_t last_activity_ms = 0U;
static bool              key_is_active    = false;

static void IR_TIM5_MicrosInit(void);

void IR_NEC_Init(void)
{
    IR_TIM5_MicrosInit();

    last_edge_us     = 0U;
    raw_frame        = 0U;
    bit_index        = 0U;
    receiving_frame  = false;
    new_press_flag   = false;
    new_repeat_flag  = false;
    repeat_counter   = 0U;
    key_is_active    = false;
}

/**
 * @brief  Configures 32-bit TIM5 as a 1 MHz (1 us) free-running stopwatch.
 */
static void IR_TIM5_MicrosInit(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM5EN;

    TIM5->CR1 &= ~TIM_CR1_CEN;
    TIM5->PSC  = ((APB1_CLOCK_HZ * 2UL) / 1000000UL) - 1UL; /* 95 -> 1 us tick */
    TIM5->ARR  = 0xFFFFFFFFUL;
    TIM5->EGR  = TIM_EGR_UG;
    TIM5->SR   = 0U;
    TIM5->CR1 |= TIM_CR1_CEN;
}

bool IR_NEC_GetEvent(IR_Event_t *event)
{
    if (new_press_flag)
    {
        new_press_flag = false;
        key_is_active  = true;

        event->type         = IR_EVENT_PRESS;
        event->address      = last_address;
        event->command      = last_command;
        event->repeat_count = 0U;
        return true;
    }

    if (new_repeat_flag)
    {
        new_repeat_flag = false;

        if (key_is_active && (repeat_counter >= IR_LONG_PRESS_REPEATS))
        {
            event->type         = IR_EVENT_HOLD;
            event->address      = last_address;
            event->command      = last_command;
            event->repeat_count = repeat_counter;
            return true;
        }
    }

    if (key_is_active && ((millis() - last_activity_ms) > IR_RELEASE_TIMEOUT_MS))
    {
        key_is_active = false;

        event->type         = IR_EVENT_RELEASE;
        event->address      = last_address;
        event->command      = last_command;
        event->repeat_count = repeat_counter;
        repeat_counter      = 0U;
        return true;
    }

    return false;
}

/**
 * @brief  Translates a NEC command byte into 0..9, or returns -1 if not a digit.
 */
int8_t IR_NEC_CommandToDigit(uint8_t cmd)
{
    switch (cmd)
    {
        case IR_KEY_0: return 0;
        case IR_KEY_1: return 1;
        case IR_KEY_2: return 2;
        case IR_KEY_3: return 3;
        case IR_KEY_4: return 4;
        case IR_KEY_5: return 5;
        case IR_KEY_6: return 6;
        case IR_KEY_7: return 7;
        case IR_KEY_8: return 8;
        case IR_KEY_9: return 9;
        default:       return -1;
    }
}

/**
 * @brief  EXTI9_5 ISR: Decodes falling-to-falling pulse gaps on PB9.
 */
void EXTI9_5_IRQHandler(void)
{
    if ((EXTI->PR & EXTI_PR_PR9) != 0U)
    {
        EXTI->PR = EXTI_PR_PR9;

        uint32_t now_us   = TIM5->CNT;
        uint32_t delta_us = now_us - last_edge_us;
        last_edge_us      = now_us;

        if ((delta_us >= NEC_START_MIN_US) && (delta_us <= NEC_START_MAX_US))
        {
            raw_frame       = 0U;
            bit_index       = 0U;
            receiving_frame = true;
            return;
        }

        if ((delta_us >= NEC_REPEAT_MIN_US) && (delta_us <= NEC_REPEAT_MAX_US))
        {
            receiving_frame = false;
            if ((millis() - last_activity_ms) <= IR_RELEASE_TIMEOUT_MS)
            {
                repeat_counter++;
                last_activity_ms = millis();
                new_repeat_flag  = true;
            }
            return;
        }

        if (receiving_frame)
        {
            if ((delta_us >= NEC_ONE_MIN_US) && (delta_us <= NEC_ONE_MAX_US))
            {
                raw_frame |= (1UL << bit_index);
                bit_index++;
            }
            else if ((delta_us >= NEC_ZERO_MIN_US) && (delta_us <= NEC_ZERO_MAX_US))
            {
                bit_index++;
            }
            else
            {
                receiving_frame = false;
                bit_index       = 0U;
                return;
            }

            if (bit_index >= 32U)
            {
                receiving_frame = false;

                uint8_t addr    = (uint8_t)(raw_frame & 0xFFU);
                uint8_t cmd     = (uint8_t)((raw_frame >> 16) & 0xFFU);
                uint8_t cmd_inv = (uint8_t)((raw_frame >> 24) & 0xFFU);

                if ((uint8_t)(cmd ^ cmd_inv) == 0xFFU)
                {
                    last_address     = addr;
                    last_command     = cmd;
                    repeat_counter   = 0U;
                    last_activity_ms = millis();
                    new_press_flag   = true;
                }
            }
        }
    }
}
