#ifndef DSHOT_H
#define DSHOT_H

#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "main.h"

extern TIM_HandleTypeDef htim3;

// 64 MHz
#define TIMER_CLOCK			HAL_RCC_GetSysClockFreq()

// Motor 1 (PC6) - TIM3 Channel 1, DMA1 Stream 0
#define MOTOR_1_TIM			(&htim3)
#define MOTOR_1_TIM_CHANNEL	TIM_CHANNEL_1

// Motor 2 (PC7) - TIM3 Channel 2, DMA1 Stream 1
#define MOTOR_2_TIM			(&htim3)
#define MOTOR_2_TIM_CHANNEL	TIM_CHANNEL_2

// Motor 3 (PC8) - TIM3 Channel 3, DMA1 Stream 2
#define MOTOR_3_TIM			(&htim3)
#define MOTOR_3_TIM_CHANNEL	TIM_CHANNEL_3

// Motor 4 (PB1) - TIM3 Channel 4, DMA1 Stream 3
#define MOTOR_4_TIM			(&htim3)
#define MOTOR_4_TIM_CHANNEL	TIM_CHANNEL_4

#define MHZ_TO_HZ(x)		((x) * 1000000)

#define DSHOT600_HZ			MHZ_TO_HZ(6)
#define DSHOT300_HZ			MHZ_TO_HZ(3)
#define DSHOT150_HZ			MHZ_TO_HZ(1.5)

#define MOTOR_BIT_0            	7
#define MOTOR_BIT_1            	15
#define MOTOR_BITLENGTH        	20

#define DSHOT_FRAME_SIZE       	16
#define DSHOT_DMA_BUFFER_SIZE   18 /* resolution + frame reset (2us) */

#define DSHOT_MIN_THROTTLE      48
#define DSHOT_MAX_THROTTLE     	2047
#define DSHOT_RANGE 			(DSHOT_MAX_THROTTLE - DSHOT_MIN_THROTTLE)

/* Enumeration */
typedef enum
{
    DSHOT150,
    DSHOT300,
    DSHOT600
} dshot_type_e;

/* Functions */
void dshot_init(dshot_type_e dshot_type);
void dshot_write(uint16_t* motor_value);


#endif /* DSHOT_H */
