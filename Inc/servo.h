#ifndef SERVO_H_
#define SERVO_H_

#include <stdint.h>
#include "stm32f411xe.h"

/* Standard 50 Hz Servo Pulse Bounds (microseconds)
 * Note: Widen to 500..2500 us if your specific SG90/MG90S requires extended range */
#define SERVO_MIN_PULSE_US      1000U   /* 0 degrees */
#define SERVO_MAX_PULSE_US      2000U   /* 180 degrees */
#define SERVO_MIN_ANGLE         0U
#define SERVO_MAX_ANGLE         180U
#define SERVO_CENTER_ANGLE      90U

/* Function Prototypes */
void Servo_Init(void);
void Servo_SetAngle(uint8_t angle);
void Servo_SetPulseUs(uint16_t pulse_us);
uint8_t Servo_GetAngle(void);
uint16_t Servo_GetPulseUs(void);

#endif /* SERVO_H_ */
