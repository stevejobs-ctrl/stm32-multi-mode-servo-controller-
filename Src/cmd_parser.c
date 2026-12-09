#include "cmd_parser.h"
#include "uart.h"
#include "servo.h"
#include "systeminit.h"
#include "printf.h"
#include <string.h>
#include <stdlib.h>

static char     line_buf[CMD_MAX_LINE_LEN];
static uint16_t line_idx = 0U;
static char     tx_msg[160];

static void CmdParser_Execute(char *cmd, bool computer_mode_active, uint8_t *out_angle, bool *angle_updated);
static void CmdParser_Print(const char *fmt, ...);

void CmdParser_Init(void)
{
    line_idx = 0U;
    memset(line_buf, 0, sizeof(line_buf));
}

void CmdParser_Process(bool computer_mode_active, uint8_t *out_angle, bool *angle_updated)
{
    uint8_t ch;

    while (UART1_ReadByte(&ch))
    {
        UART1_SendByte(ch); /* Echo character */

        if ((ch == '\r') || (ch == '\n'))
        {
            if (line_idx > 0U)
            {
                line_buf[line_idx] = '\0';
                UART1_SendString("\r\n");
                CmdParser_Execute(line_buf, computer_mode_active, out_angle, angle_updated);
                line_idx = 0U;
            }
        }
        else if ((ch == '\b') || (ch == 0x7FU))
        {
            if (line_idx > 0U)
            {
                line_idx--;
                UART1_SendString(" \b");
            }
        }
        else if (line_idx < (CMD_MAX_LINE_LEN - 1U))
        {
            line_buf[line_idx++] = (char)ch;
        }
        else
        {
            line_idx = 0U;
            CmdParser_Print("\r\n[ERR] Command too long\r\n");
        }
    }
}

static void CmdParser_Execute(char *cmd, bool computer_mode_active, uint8_t *out_angle, bool *angle_updated)
{
    char *token = strtok(cmd, " ");
    if (token == NULL) return;

    if (strcmp(token, "PING") == 0)
    {
        CmdParser_Print("PONG (Uptime: %lu ms)\r\n", millis());
    }
    else if (strcmp(token, "STATUS") == 0)
    {
        CmdParser_Print("Mode: %s | Angle: %u deg | Pulse: %u us\r\n",
                        computer_mode_active ? "COMPUTER [ON]" : "LOCKED (Select Mode 3 on LCD)",
                        Servo_GetAngle(),
                        Servo_GetPulseUs());
    }
    else if (strcmp(token, "HELP") == 0)
    {
        CmdParser_Print("Commands:\r\n"
                        "  SERVO <0-180> - Set servo angle (requires Mode 3 [ON])\r\n"
                        "  CENTER        - Move servo to 90 deg (requires Mode 3 [ON])\r\n"
                        "  STATUS        - Show current angle, pulse & mode lock\r\n"
                        "  PING          - Check connection\r\n");
    }
    else if (strcmp(token, "CENTER") == 0)
    {
        if (!computer_mode_active)
        {
            CmdParser_Print("[WARN] Select '3: COMPUTER MODE' and press OK on LCD first.\r\n");
            return;
        }
        *out_angle     = SERVO_CENTER_ANGLE;
        *angle_updated = true;
        CmdParser_Print("[OK] Servo centered to 90 deg\r\n");
    }
    else if (strcmp(token, "SERVO") == 0)
    {
        if (!computer_mode_active)
        {
            CmdParser_Print("[WARN] Select '3: COMPUTER MODE' and press OK on LCD first.\r\n");
            return;
        }

        char *arg = strtok(NULL, " ");
        if (arg == NULL)
        {
            CmdParser_Print("[ERR] Usage: SERVO <0-180>\r\n");
            return;
        }

        int angle = atoi(arg);
        if ((angle < 0) || (angle > 180))
        {
            CmdParser_Print("[ERR] Angle %d out of range (0-180)\r\n", angle);
        }
        else
        {
            *out_angle     = (uint8_t)angle;
            *angle_updated = true;
            CmdParser_Print("[OK] Servo set to %d deg\r\n", angle);
        }
    }
    else
    {
        CmdParser_Print("[ERR] Unknown command '%s'. Type HELP.\r\n", token);
    }
}

static void CmdParser_Print(const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(tx_msg, sizeof(tx_msg), fmt, args);
    va_end(args);

    if (len > 0)
    {
        UART1_SendString(tx_msg);
    }
}
