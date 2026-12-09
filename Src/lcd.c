#include "lcd.h"
#include "systeminit.h"

#define LCD_RS_PIN      1U      /* PA1 */
#define LCD_EN_PIN      2U      /* PA2 */

static void LCD_RSHigh(void) { GPIOA->BSRR = (1UL << LCD_RS_PIN); }
static void LCD_RSLow(void)  { GPIOA->BSRR = (1UL << (LCD_RS_PIN + 16U)); }

static void LCD_PulseEnable(void)
{
    delay_us(2);
    GPIOA->BSRR = (1UL << LCD_EN_PIN);
    delay_us(2);
    GPIOA->BSRR = (1UL << (LCD_EN_PIN + 16U));
    delay_us(2);
}

static void LCD_PutNibble(uint8_t nibble)
{
    uint32_t clear_bits = (0x0FUL << 4U) << 16U;
    uint32_t set_bits   = ((uint32_t)(nibble & 0x0FU) << 4U);
    GPIOA->BSRR = clear_bits | set_bits;
}

static void LCD_SendCommand(uint8_t cmd)
{
    LCD_RSLow();
    LCD_PutNibble(cmd >> 4U);
    LCD_PulseEnable();
    LCD_PutNibble(cmd & 0x0FU);
    LCD_PulseEnable();
    delay_us(50);
}

static void LCD_SendInitNibble(uint8_t nibble)
{
    LCD_RSLow();
    LCD_PutNibble(nibble);
    LCD_PulseEnable();
}

void LCD_Init(void)
{
    LCD_RSLow();
    delay_ms(50);

    LCD_SendInitNibble(0x03U); delay_ms(5);
    LCD_SendInitNibble(0x03U); delay_us(150);
    LCD_SendInitNibble(0x03U); delay_us(150);
    LCD_SendInitNibble(0x02U); delay_us(150);

    LCD_SendCommand(0x28U);     /* 4-bit, 2 lines, 5x8 font */
    LCD_SendCommand(0x0CU);     /* Display ON, Cursor OFF */
    LCD_Clear();
    LCD_SendCommand(0x06U);     /* Entry mode: increment */
}

void LCD_Clear(void)
{
    LCD_SendCommand(0x01U);
    delay_ms(2);
}

void LCD_SetCursor(uint8_t row, uint8_t col)
{
    if (row >= LCD_ROWS) row = 0U;
    if (col >= LCD_COLS) col = 0U;
    uint8_t addr = (row == 0U) ? (0x00U + col) : (0x40U + col);
    LCD_SendCommand(0x80U | addr);
}

void LCD_WriteChar(char ch)
{
    LCD_RSHigh();
    LCD_PutNibble((uint8_t)ch >> 4U);
    LCD_PulseEnable();
    LCD_PutNibble((uint8_t)ch & 0x0FU);
    LCD_PulseEnable();
    delay_us(50);
}

void LCD_WriteString(const char *str)
{
    while (*str != '\0')
    {
        LCD_WriteChar(*str++);
    }
}

void LCD_WriteLine(uint8_t row, const char *str)
{
    LCD_SetCursor(row, 0U);
    uint8_t col = 0U;

    while ((col < LCD_COLS) && (str[col] != '\0'))
    {
        LCD_WriteChar(str[col]);
        col++;
    }
    while (col < LCD_COLS)
    {
        LCD_WriteChar(' ');
        col++;
    }
}
