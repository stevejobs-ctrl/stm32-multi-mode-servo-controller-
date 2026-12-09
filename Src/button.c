#include "button.h"
#include "systeminit.h"

typedef struct
{
    GPIO_TypeDef *port;
    uint16_t      pin_mask;
    bool          stable_state;
    bool          last_reading;
    uint32_t      last_debounce_ms;
} Button_State_t;

static Button_State_t buttons[BTN_COUNT] =
{
    [BTN_NEXT] = { .port = GPIOB, .pin_mask = GPIO_IDR_ID0 },   /* PB0 */
    [BTN_OK]   = { .port = GPIOA, .pin_mask = GPIO_IDR_ID3 }    /* PA3 */
};

void Buttons_Init(void)
{
    uint32_t now = millis();
    for (uint8_t i = 0U; i < BTN_COUNT; i++)
    {
        bool raw = ((buttons[i].port->IDR & buttons[i].pin_mask) != 0U);
        buttons[i].stable_state     = raw;
        buttons[i].last_reading     = raw;
        buttons[i].last_debounce_ms = now;
    }
}

bool Button_WasPressed(Button_ID_t id)
{
    if (id >= BTN_COUNT) return false;

    Button_State_t *btn            = &buttons[id];
    bool            press_detected = false;
    bool            current        = ((btn->port->IDR & btn->pin_mask) != 0U);

    if (current != btn->last_reading)
    {
        btn->last_debounce_ms = millis();
        btn->last_reading     = current;
    }

    if ((millis() - btn->last_debounce_ms) >= BUTTON_DEBOUNCE_MS)
    {
        if (current != btn->stable_state)
        {
            btn->stable_state = current;
            if (btn->stable_state == false)
            {
                press_detected = true;
            }
        }
    }

    return press_detected;
}
