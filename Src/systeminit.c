#include "systeminit.h"

static volatile uint32_t ms_ticks = 0U;

/**
 * @brief  Configures FPU, Power Scale 1, Flash 3WS latency, 96 MHz PLL clock,
 *         and SysTick timer. Called automatically before main() by startup code.
 */
void SystemInit(void)
{
    /* 1. Enable Hardware Floating-Point Unit (CP10 & CP11 Full Access) */
    SCB->CPACR |= ((3UL << (10U * 2U)) | (3UL << (11U * 2U)));
    __DSB();
    __ISB();

    /* 2. Enable Power Control clock and select Voltage Regulator Scale 1 (84-100 MHz) */
    RCC->APB1ENR |= RCC_APB1ENR_PWREN;
    PWR->CR |= PWR_CR_VOS;

    /* 3. Enable 8 MHz HSE crystal and wait until stable */
    RCC->CR &= ~RCC_CR_HSEBYP;
    RCC->CR |= RCC_CR_HSEON;
    while ((RCC->CR & RCC_CR_HSERDY) == 0U) { }

    /* 4. Configure Flash caches, prefetch, and 3 Wait States (90-100 MHz) */
    FLASH->ACR = FLASH_ACR_ICEN
               | FLASH_ACR_DCEN
               | FLASH_ACR_PRFTEN
               | FLASH_ACR_LATENCY_3WS;

    /* 5. Configure Bus Prescalers: AHB = /1 (96 MHz), APB1 = /2 (48 MHz), APB2 = /1 (96 MHz) */
    RCC->CFGR &= ~(RCC_CFGR_HPRE | RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_HPRE_DIV1
              |  RCC_CFGR_PPRE1_DIV2
              |  RCC_CFGR_PPRE2_DIV1;

    /* 6. Configure PLL: VCO_in = 8MHz/4 = 2MHz, VCO_out = 2MHz*96 = 192MHz, SYSCLK = 192/2 = 96MHz */
    RCC->PLLCFGR = (4U  << RCC_PLLCFGR_PLLM_Pos)
                 | (96U << RCC_PLLCFGR_PLLN_Pos)
                 | (0U  << RCC_PLLCFGR_PLLP_Pos)
                 | (4U  << RCC_PLLCFGR_PLLQ_Pos)
                 | RCC_PLLCFGR_PLLSRC_HSE;

    /* 7. Enable PLL and wait for lock */
    RCC->CR |= RCC_CR_PLLON;
    while ((RCC->CR & RCC_CR_PLLRDY) == 0U) { }

    /* 8. Switch System Clock to PLL */
    RCC->CFGR &= ~RCC_CFGR_SW;
    RCC->CFGR |= RCC_CFGR_SW_PLL;
    while ((RCC->CFGR & RCC_CFGR_SWS) != RCC_CFGR_SWS_PLL) { }

    /* 9. Start 1 ms SysTick timer */
    SysTick_Init();
}

/**
 * @brief  Configures SysTick to generate an interrupt every 1 ms at 96 MHz.
 */
void SysTick_Init(void)
{
    SysTick->LOAD = (SYSCLK_FREQ_HZ / 1000UL) - 1UL;
    SysTick->VAL  = 0UL;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk
                  | SysTick_CTRL_TICKINT_Msk
                  | SysTick_CTRL_ENABLE_Msk;
}

void SysTick_Handler(void)
{
    ms_ticks++;
}

uint32_t millis(void)
{
    return ms_ticks;
}

void delay_ms(uint32_t ms)
{
    uint32_t start = ms_ticks;
    while ((ms_ticks - start) < ms) { }
}

void delay_us(uint32_t us)
{
    uint32_t ticks_needed = us * (SYSCLK_FREQ_HZ / 1000000UL);
    uint32_t reload       = SysTick->LOAD;
    uint32_t prev_val     = SysTick->VAL;
    uint32_t elapsed      = 0UL;

    while (elapsed < ticks_needed)
    {
        uint32_t curr_val = SysTick->VAL;
        if (curr_val <= prev_val)
        {
            elapsed += (prev_val - curr_val);
        }
        else
        {
            elapsed += (prev_val + (reload - curr_val) + 1UL);
        }
        prev_val = curr_val;
    }
}


