#ifndef BUTTON_H_
#define BUTTON_H_

#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"

#define BUTTON_DEBOUNCE_MS      40U

typedef enum
{
    BTN_NEXT = 0,   /* PB0: Cycles menu screens */
    BTN_OK,         /* PA3: Confirms or exits active mode */
    BTN_COUNT
} Button_ID_t;

void Buttons_Init(void);
bool Button_WasPressed(Button_ID_t id);

#endif /* BUTTON_H_ */
