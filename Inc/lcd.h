#ifndef LCD_H_
#define LCD_H_

#include <stdint.h>
#include "stm32f411xe.h"

#define LCD_ROWS        2U
#define LCD_COLS        16U

void LCD_Init(void);
void LCD_Clear(void);
void LCD_SetCursor(uint8_t row, uint8_t col);
void LCD_WriteChar(char ch);
void LCD_WriteString(const char *str);
void LCD_WriteLine(uint8_t row, const char *str);

#endif /* LCD_H_ */
