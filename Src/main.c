#include <stdint.h>
#include <stdbool.h>
#include "stm32f411xe.h"
#include "systeminit.h"
#include "pinset.h"
#include "lcd.h"
#include "button.h"
#include "servo.h"
#include "adc_pot.h"
#include "ir_nec.h"
#include "uart.h"
#include "cmd_parser.h"
#include "printf.h"

/* Timing & Control Constants */
#define POT_POLL_INTERVAL_MS        20U     /* 50 Hz potentiometer sample rate */
#define POT_ANGLE_DEADBAND          2U      /* Ignore <2 deg jitter */
#define IR_TAP_STEP_DEG             5U      /* VOL+/VOL- short press step */
#define IR_HOLD_STEP_DEG            3U      /* VOL+/VOL- long hold sweep step */
#define IR_DIGIT_TIMEOUT_MS         800U    /* Auto-apply typed digits after 0.8s */

/* UI Menu Screens */
typedef enum
{
    UI_SCREEN_SPLASH = 0,   /* Power-on welcome screen */
    UI_SCREEN_MANUAL,       /* Mode 1: Potentiometer (PB1) */
    UI_SCREEN_REMOTE,       /* Mode 2: IR Remote (PB9) */
    UI_SCREEN_COMPUTER      /* Mode 3: PC UART Console (PA9/PA10) */
} UI_Screen_t;

/* Private Function Prototypes */
static UI_Screen_t UI_GetNextScreen(UI_Screen_t current);
static void UI_RenderFullScreen(UI_Screen_t screen, bool is_active, uint8_t angle);
static void UI_UpdateAngleLine(uint8_t angle);

int main(void)
{
    char        text_buf[32];
    UI_Screen_t current_screen  = UI_SCREEN_SPLASH;
    bool        mode_active     = false;

    uint8_t     target_angle    = SERVO_CENTER_ANGLE;
    uint8_t     last_lcd_angle  = 255U;   /* Force initial draw when active */
    uint32_t    last_pot_ms     = 0U;

    /* IR Multi-Digit Typing State */
    uint16_t    ir_typed_val    = 0U;
    uint8_t     ir_digit_count  = 0U;
    uint32_t    ir_last_digit_ms = 0U;

    /* 1. Initialize all GPIO pins */
    Pinset_InitAll();

    /* 2. Initialize LCD first (before servo motor current surge) */
    LCD_Init();
    Buttons_Init();
    UI_RenderFullScreen(current_screen, mode_active, target_angle);

    /* 3. Initialize UART1, Command Parser, ADC Potentiometer, and IR Decoder */
    UART1_Init(UART1_BAUDRATE);
    CmdParser_Init();
    ADC_Pot_Init();
    IR_NEC_Init();

    /* 4. Initialize Servo PWM (centers servo to 90 deg) */
    Servo_Init();
    delay_ms(100);

    UART1_SendString("\r\n========================================\r\n"
                     " STM32F411 Servo Controller Ready\r\n"
                     " Select Mode 3 on LCD for UART Control\r\n"
                     " Type HELP for commands\r\n"
                     "========================================\r\n");

    /* 5. Main Non-Blocking Control Loop */
    while (1)
    {
        /* -----------------------------------------------------------------
         * A. PUSH BUTTON NAVIGATION (PB0 = NEXT, PA3 = OK)
         * ----------------------------------------------------------------- */
        if (Button_WasPressed(BTN_NEXT))
        {
            if (mode_active)
            {
                /* Exit active mode safely back to browsing */
                mode_active    = false;
                ir_digit_count = 0U;
                ir_typed_val   = 0U;
            }
            else
            {
                current_screen = UI_GetNextScreen(current_screen);
            }
            last_lcd_angle = 255U;
            UI_RenderFullScreen(current_screen, mode_active, target_angle);
        }

        if (Button_WasPressed(BTN_OK))
        {
            if (current_screen == UI_SCREEN_SPLASH)
            {
                current_screen = UI_SCREEN_MANUAL;
                mode_active    = false;
            }
            else
            {
                mode_active    = !mode_active;
                ir_digit_count = 0U;
                ir_typed_val   = 0U;
            }
            last_lcd_angle = 255U;
            UI_RenderFullScreen(current_screen, mode_active, target_angle);
        }

        /* -----------------------------------------------------------------
         * B. MODE 1: MANUAL CONTROL (POTENTIOMETER ON PB1)
         * ----------------------------------------------------------------- */
        if (mode_active && (current_screen == UI_SCREEN_MANUAL))
        {
            if ((millis() - last_pot_ms) >= POT_POLL_INTERVAL_MS)
            {
                last_pot_ms = millis();
                uint8_t pot_angle = ADC_Pot_ReadAngle();

                int16_t diff = (int16_t)pot_angle - (int16_t)target_angle;
                if (diff < 0) diff = -diff;

                if ((uint8_t)diff >= POT_ANGLE_DEADBAND)
                {
                    target_angle = pot_angle;
                    Servo_SetAngle(target_angle);
                    UI_UpdateAngleLine(target_angle);
                }
            }
        }

        /* -----------------------------------------------------------------
         * C. MODE 2: REMOTE CONTROL (NEC IR RECEIVER ON PB9)
         * ----------------------------------------------------------------- */
        IR_Event_t ir_ev;
        if (IR_NEC_GetEvent(&ir_ev))
        {
            if (mode_active && (current_screen == UI_SCREEN_REMOTE))
            {
                /* 1. Handle Digit Keys (0..9) on initial PRESS only */
                if (ir_ev.type == IR_EVENT_PRESS)
                {
                    int8_t digit = IR_NEC_CommandToDigit(ir_ev.command);
                    if (digit >= 0)
                    {
                        ir_typed_val     = (uint16_t)((ir_typed_val * 10U) + (uint8_t)digit);
                        ir_digit_count++;
                        ir_last_digit_ms = millis();

                        snprintf(text_buf, sizeof(text_buf), "Typing: %3u deg ", ir_typed_val);
                        LCD_WriteLine(1U, text_buf);

                        /* Apply immediately if 3 digits entered (e.g., 1-3-5) */
                        if (ir_digit_count >= 3U)
                        {
                            if (ir_typed_val <= SERVO_MAX_ANGLE)
                            {
                                target_angle = (uint8_t)ir_typed_val;
                                Servo_SetAngle(target_angle);
                            }
                            else
                            {
                                LCD_WriteLine(1U, "Err: Max 180 deg");
                                delay_ms(600);
                            }
                            ir_typed_val   = 0U;
                            ir_digit_count = 0U;
                            UI_UpdateAngleLine(target_angle);
                        }
                    }
                }

                /* 2. Handle VOL+ (0x16) and VOL- (0x19) for Short Press & Long Hold */
                if ((ir_ev.type == IR_EVENT_PRESS) || (ir_ev.type == IR_EVENT_HOLD))
                {
                    uint8_t step = (ir_ev.type == IR_EVENT_PRESS) ? IR_TAP_STEP_DEG : IR_HOLD_STEP_DEG;

                    if (ir_ev.command == IR_KEY_VOL_UP)
                    {
                        ir_digit_count = 0U;
                        ir_typed_val   = 0U;
                        target_angle   = (target_angle + step <= SERVO_MAX_ANGLE)
                                       ? (target_angle + step) : SERVO_MAX_ANGLE;
                        Servo_SetAngle(target_angle);
                        UI_UpdateAngleLine(target_angle);
                    }
                    else if (ir_ev.command == IR_KEY_VOL_DOWN)
                    {
                        ir_digit_count = 0U;
                        ir_typed_val   = 0U;
                        target_angle   = (target_angle >= step)
                                       ? (target_angle - step) : SERVO_MIN_ANGLE;
                        Servo_SetAngle(target_angle);
                        UI_UpdateAngleLine(target_angle);
                    }
                }
            }
        }

        /* Auto-apply 1- or 2-digit IR entries after 800 ms pause */
        if (mode_active && (current_screen == UI_SCREEN_REMOTE) && (ir_digit_count > 0U))
        {
            if ((millis() - ir_last_digit_ms) >= IR_DIGIT_TIMEOUT_MS)
            {
                if (ir_typed_val <= SERVO_MAX_ANGLE)
                {
                    target_angle = (uint8_t)ir_typed_val;
                    Servo_SetAngle(target_angle);
                }
                else
                {
                    LCD_WriteLine(1U, "Err: Max 180 deg");
                    delay_ms(600);
                }
                ir_typed_val   = 0U;
                ir_digit_count = 0U;
                UI_UpdateAngleLine(target_angle);
            }
        }

        /* -----------------------------------------------------------------
         * D. MODE 3: COMPUTER CONTROL (UART1 CONSOLE ON PA9/PA10)
         * ----------------------------------------------------------------- */
        bool uart_angle_changed = false;
        bool is_computer_active = (mode_active && (current_screen == UI_SCREEN_COMPUTER));

        CmdParser_Process(is_computer_active, &target_angle, &uart_angle_changed);

        if (uart_angle_changed)
        {
            Servo_SetAngle(target_angle);
            UI_UpdateAngleLine(target_angle);
        }

        /* Keep live angle synced when first entering an active mode */
        if (mode_active && (last_lcd_angle != target_angle) && (ir_digit_count == 0U))
        {
            last_lcd_angle = target_angle;
            UI_UpdateAngleLine(target_angle);
        }
    }
}

/**
 * @brief  Circular screen transition: Splash -> Manual -> Remote -> Computer -> Splash
 */
static UI_Screen_t UI_GetNextScreen(UI_Screen_t current)
{
    switch (current)
    {
        case UI_SCREEN_SPLASH:   return UI_SCREEN_MANUAL;
        case UI_SCREEN_MANUAL:   return UI_SCREEN_REMOTE;
        case UI_SCREEN_REMOTE:   return UI_SCREEN_COMPUTER;
        case UI_SCREEN_COMPUTER:
        default:                 return UI_SCREEN_SPLASH;
    }
}

/**
 * @brief  Renders both lines of the 16x2 LCD when switching screens or states.
 */

/**
 * @brief  Renders both lines of the 16x2 LCD when switching screens or states.
 */
static void UI_RenderFullScreen(UI_Screen_t screen, bool is_active, uint8_t angle)
{
    switch (screen)
    {
        case UI_SCREEN_SPLASH:
            LCD_WriteLine(0U, "SERVO CONTROLLER");
            LCD_WriteLine(1U, "Press NEXT->Menu");
            break;

        case UI_SCREEN_MANUAL:
            if (!is_active)
            {
                LCD_WriteLine(0U, "1: MANUAL MODE  ");
                LCD_WriteLine(1U, "Press OK to Use ");
            }
            else
            {
                LCD_WriteLine(0U, "1: MANUAL   [ON]");
                UI_UpdateAngleLine(angle);
            }
            break;

        case UI_SCREEN_REMOTE:
            if (!is_active)
            {
                LCD_WriteLine(0U, "2: REMOTE MODE  ");
                LCD_WriteLine(1U, "Press OK to Use ");
            }
            else
            {
                LCD_WriteLine(0U, "2: REMOTE   [ON]");
                UI_UpdateAngleLine(angle);
            }
            break;

        case UI_SCREEN_COMPUTER:
            if (!is_active)
            {
                LCD_WriteLine(0U, "3: COMPUTER MODE");
                LCD_WriteLine(1U, "Press OK to Use ");
            }
            else
            {
                LCD_WriteLine(0U, "3: COMPUTER [ON]");
                UI_UpdateAngleLine(angle);
            }
            break;

        default:
            break;
    }
}

/**
 * @brief  Updates Row 2 with the formatted live servo angle and PWM pulse width.
 */
static void UI_UpdateAngleLine(uint8_t angle)
{
    char line_buf[20];
    snprintf(line_buf, sizeof(line_buf), "Ang:%3ud %4uus", angle, Servo_GetPulseUs());
    LCD_WriteLine(1U, line_buf);
}
