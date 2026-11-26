#ifndef ESC_ID_H
#define ESC_ID_H

#include <stdint.h>

#define ESC_MOTOR_UNKNOWN  0xFFu

/* Call once at boot, after HAL_Init(). Reads the chip UID and looks up the motor number. */
void    EscId_Init(void);

/* Motor number from the table, or ESC_MOTOR_UNKNOWN if this board isn't listed. */
uint8_t EscId_MotorNum(void);

/* Sends the 12 UID bytes out the telemetry UART (for filling in the table). */
void    EscId_SendUid(void);

/* This board's UID. Add it to Live Expressions in the debugger to read it. */
extern volatile uint32_t g_uid[3];

#endif /* ESC_ID_H */
