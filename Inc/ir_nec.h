#ifndef IR_NEC_H_
#define IR_NEC_H_

#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"

/* Your Verified DVD / Car MP3 NEC Remote Command Codes (Addr: 0x00) */
#define IR_KEY_0            0x0DU
#define IR_KEY_1            0x0CU
#define IR_KEY_2            0x18U
#define IR_KEY_3            0x5EU
#define IR_KEY_4            0x08U
#define IR_KEY_5            0x1CU
#define IR_KEY_6            0x5AU
#define IR_KEY_7            0x42U
#define IR_KEY_8            0x52U
#define IR_KEY_9            0x4AU
#define IR_KEY_VOL_UP       0x16U
#define IR_KEY_VOL_DOWN     0x19U

/* Long-hold & release detection thresholds */
#define IR_LONG_PRESS_REPEATS   3U      /* ~330 ms before HOLD events trigger */
#define IR_RELEASE_TIMEOUT_MS   160U    /* Silence timeout for button release */

typedef enum
{
    IR_EVENT_NONE = 0,
    IR_EVENT_PRESS,
    IR_EVENT_HOLD,
    IR_EVENT_RELEASE
} IR_EventType_t;

typedef struct
{
    IR_EventType_t type;
    uint8_t        address;
    uint8_t        command;
    uint16_t       repeat_count;
} IR_Event_t;

/* Function Prototypes */
void IR_NEC_Init(void);
bool IR_NEC_GetEvent(IR_Event_t *event);
int8_t IR_NEC_CommandToDigit(uint8_t cmd);

#endif /* IR_NEC_H_ */
