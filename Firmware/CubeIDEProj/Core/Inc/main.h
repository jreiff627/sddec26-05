/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.h
  * @brief          : Header for main.c file.
  *                   This file contains the common defines of the application.
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */

/* Define to prevent recursive inclusion -------------------------------------*/
#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* Includes ------------------------------------------------------------------*/
#include "stm32h7xx_hal.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdbool.h>
#include "cmsis_os.h"
#include "cJSON.h"
#include "USBComms.h"
#include "M24512.h"
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */
typedef struct {
    uint8_t  idx;     // 0..3 = single motor, MOTOR_IDX_ALL = all motors
    uint16_t value;
} MotorCmd_t;

/* USER CODE END ET */

/* Exported constants --------------------------------------------------------*/
/* USER CODE BEGIN EC */
/* USER CODE END EC */

/* Exported macro ------------------------------------------------------------*/
/* USER CODE BEGIN EM */

/* USER CODE END EM */

void HAL_TIM_MspPostInit(TIM_HandleTypeDef *htim);

/* Exported functions prototypes ---------------------------------------------*/
void Error_Handler(void);

/* USER CODE BEGIN EFP */
extern osSemaphoreId_t IdleMotorsSemHandle;
extern osSemaphoreId_t ArmSemHandle;
extern osSemaphoreId_t ZeroThrottleSemHandle;
extern osSemaphoreId_t QuaternioSemHandle;
extern osSemaphoreId_t ReceiverSemHandle;
extern osSemaphoreId_t LogSemHandle;
extern osSemaphoreId_t ClearSemHandle;
extern osSemaphoreId_t ErpmSemHandle;

extern osMessageQueueId_t DShotWrite_QueueHandle;

extern osMutexId_t DShotWrite_MutexHandle;
extern osMutexId_t log_mutexHandle;
extern osMutexId_t i2c4_mutexHandle;
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define SPI4_CS_Pin_Pin GPIO_PIN_15
#define SPI4_CS_Pin_GPIO_Port GPIOE

/* USER CODE BEGIN Private defines */
#define HAL_3S_DELAY 3000U
#define MOTOR_IDX_ALL  4
/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
