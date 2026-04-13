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
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "cmsis_os.h"
#include "USBComms.h"
#include "cJSON.h"
/* USER CODE END Includes */

/* Exported types ------------------------------------------------------------*/
/* USER CODE BEGIN ET */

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
extern osSemaphoreId_t IdleMotor1SemHandle;
extern osSemaphoreId_t IdleMotor2SemHandle;
extern osSemaphoreId_t IdleMotor3SemHandle;
extern osSemaphoreId_t IdleMotor4SemHandle;
extern osSemaphoreId_t ArmSemHandle;
extern osSemaphoreId_t ZeroThrottleSemHandle;
extern osSemaphoreId_t QuaternionSemHandle;

extern osMessageQueueId_t DShotWrite_QueueHandle;
extern osMessageQueueId_t DShotWriteMotor1_QueueHandle;
extern osMessageQueueId_t DShotWriteMotor2_QueueHandle;
extern osMessageQueueId_t DShotWriteMotor3_QueueHandle;
extern osMessageQueueId_t DShotWriteMotor4_QueueHandle;

extern osMutexId_t DShotWrite_MutexHandle;
/* USER CODE END EFP */

/* Private defines -----------------------------------------------------------*/
#define GPS_NRST_Pin GPIO_PIN_2
#define GPS_NRST_GPIO_Port GPIOA
#define GPS_LNEn_Pin GPIO_PIN_3
#define GPS_LNEn_GPIO_Port GPIOA
#define DSHOT_CH4_Pin GPIO_PIN_1
#define DSHOT_CH4_GPIO_Port GPIOB
#define DSHOT_CH1_Pin GPIO_PIN_6
#define DSHOT_CH1_GPIO_Port GPIOC
#define DSHOT_CH2_Pin GPIO_PIN_7
#define DSHOT_CH2_GPIO_Port GPIOC
#define DSHOT_CH3_Pin GPIO_PIN_8
#define DSHOT_CH3_GPIO_Port GPIOC

/* USER CODE BEGIN Private defines */

/* USER CODE END Private defines */

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
