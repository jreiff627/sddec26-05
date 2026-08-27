/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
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
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "cmsis_os.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdint.h>
#include <stdio.h>
#include <stdio.h>
#include "String.h"
#include "CRC.h"
#include "dshot.h"
#include "tusb.h"
#include "CRSF_Comm.h"
#include "MMC5983MA.h"
#include "BNO055.h"
#include "quaternionHelpers.h"
#include "ICM40609.h"
#include "TeseoLIV3R.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc3;

I2C_HandleTypeDef hi2c1;
I2C_HandleTypeDef hi2c2;
I2C_HandleTypeDef hi2c3;
I2C_HandleTypeDef hi2c4;

SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi4;

TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim12;
DMA_HandleTypeDef hdma_tim3_ch1;
DMA_HandleTypeDef hdma_tim3_ch2;
DMA_HandleTypeDef hdma_tim3_ch3;
DMA_HandleTypeDef hdma_tim3_ch4;

UART_HandleTypeDef huart4;
UART_HandleTypeDef huart8;
UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_rx;

PCD_HandleTypeDef hpcd_USB_OTG_FS;

/* Definitions for LEDTask1 */
osThreadId_t LEDTask1Handle;
const osThreadAttr_t LEDTask1_attributes = {
  .name = "LEDTask1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for SendComms */
osThreadId_t SendCommsHandle;
const osThreadAttr_t SendComms_attributes = {
  .name = "SendComms",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for StreamQuaternio */
osThreadId_t StreamQuaternioHandle;
const osThreadAttr_t StreamQuaternio_attributes = {
  .name = "StreamQuaternio",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for IdleMotor1 */
osThreadId_t IdleMotor1Handle;
const osThreadAttr_t IdleMotor1_attributes = {
  .name = "IdleMotor1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for IdleMotor2 */
osThreadId_t IdleMotor2Handle;
const osThreadAttr_t IdleMotor2_attributes = {
  .name = "IdleMotor2",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for IdleMotor3 */
osThreadId_t IdleMotor3Handle;
const osThreadAttr_t IdleMotor3_attributes = {
  .name = "IdleMotor3",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityBelowNormal,
};
/* Definitions for IdleMotor4 */
osThreadId_t IdleMotor4Handle;
const osThreadAttr_t IdleMotor4_attributes = {
  .name = "IdleMotor4",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for Arm_Task */
osThreadId_t Arm_TaskHandle;
const osThreadAttr_t Arm_Task_attributes = {
  .name = "Arm_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for ZeroThrottle */
osThreadId_t ZeroThrottleHandle;
const osThreadAttr_t ZeroThrottle_attributes = {
  .name = "ZeroThrottle",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWrite_Task */
osThreadId_t DShotWrite_TaskHandle;
const osThreadAttr_t DShotWrite_Task_attributes = {
  .name = "DShotWrite_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DSWriteMotor1 */
osThreadId_t DSWriteMotor1Handle;
const osThreadAttr_t DSWriteMotor1_attributes = {
  .name = "DSWriteMotor1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DSWriteMotor2 */
osThreadId_t DSWriteMotor2Handle;
const osThreadAttr_t DSWriteMotor2_attributes = {
  .name = "DSWriteMotor2",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DSWriteMotor3 */
osThreadId_t DSWriteMotor3Handle;
const osThreadAttr_t DSWriteMotor3_attributes = {
  .name = "DSWriteMotor3",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DSWriteMotor4 */
osThreadId_t DSWriteMotor4Handle;
const osThreadAttr_t DSWriteMotor4_attributes = {
  .name = "DSWriteMotor4",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for ELRS_Comms_Task */
osThreadId_t ELRS_Comms_TaskHandle;
const osThreadAttr_t ELRS_Comms_Task_attributes = {
  .name = "ELRS_Comms_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for DShotWrite_Queue */
osMessageQueueId_t DShotWrite_QueueHandle;
const osMessageQueueAttr_t DShotWrite_Queue_attributes = {
  .name = "DShotWrite_Queue"
};
/* Definitions for DShotMotor1_Queue */
osMessageQueueId_t DShotMotor1_QueueHandle;
const osMessageQueueAttr_t DShotMotor1_Queue_attributes = {
  .name = "DShotMotor1_Queue"
};
/* Definitions for DShotMotor2_Queue */
osMessageQueueId_t DShotMotor2_QueueHandle;
const osMessageQueueAttr_t DShotMotor2_Queue_attributes = {
  .name = "DShotMotor2_Queue"
};
/* Definitions for DShotMotor3_Queue */
osMessageQueueId_t DShotMotor3_QueueHandle;
const osMessageQueueAttr_t DShotMotor3_Queue_attributes = {
  .name = "DShotMotor3_Queue"
};
/* Definitions for DShotMotor4_Queue */
osMessageQueueId_t DShotMotor4_QueueHandle;
const osMessageQueueAttr_t DShotMotor4_Queue_attributes = {
  .name = "DShotMotor4_Queue"
};
/* Definitions for DShotWrite_Mutex */
osMutexId_t DShotWrite_MutexHandle;
const osMutexAttr_t DShotWrite_Mutex_attributes = {
  .name = "DShotWrite_Mutex"
};
/* Definitions for IdleMotor1Sem */
osSemaphoreId_t IdleMotor1SemHandle;
const osSemaphoreAttr_t IdleMotor1Sem_attributes = {
  .name = "IdleMotor1Sem"
};
/* Definitions for IdleMotor2Sem */
osSemaphoreId_t IdleMotor2SemHandle;
const osSemaphoreAttr_t IdleMotor2Sem_attributes = {
  .name = "IdleMotor2Sem"
};
/* Definitions for IdleMotor3Sem */
osSemaphoreId_t IdleMotor3SemHandle;
const osSemaphoreAttr_t IdleMotor3Sem_attributes = {
  .name = "IdleMotor3Sem"
};
/* Definitions for IdleMotor4Sem */
osSemaphoreId_t IdleMotor4SemHandle;
const osSemaphoreAttr_t IdleMotor4Sem_attributes = {
  .name = "IdleMotor4Sem"
};
/* Definitions for ArmSem */
osSemaphoreId_t ArmSemHandle;
const osSemaphoreAttr_t ArmSem_attributes = {
  .name = "ArmSem"
};
/* Definitions for ZeroThrottleSem */
osSemaphoreId_t ZeroThrottleSemHandle;
const osSemaphoreAttr_t ZeroThrottleSem_attributes = {
  .name = "ZeroThrottleSem"
};
/* Definitions for QuaternioSem */
osSemaphoreId_t QuaternioSemHandle;
const osSemaphoreAttr_t QuaternioSem_attributes = {
  .name = "QuaternioSem"
};
/* USER CODE BEGIN PV */
volatile uint8_t resetQuatFlag = 0;

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
static void MPU_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_I2C1_Init(void);
static void MX_I2C2_Init(void);
static void MX_ADC3_Init(void);
static void MX_I2C3_Init(void);
static void MX_TIM12_Init(void);
static void MX_UART8_Init(void);
static void MX_SPI1_Init(void);
static void MX_TIM3_Init(void);
static void MX_USB_OTG_FS_PCD_Init(void);
static void MX_I2C4_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_SPI4_Init(void);
static void MX_UART4_Init(void);
void StartLEDTask(void *argument);
void Start_Send_Comms(void *argument);
void Start_StreamQuaternion(void *argument);
void EnterIdleMotor1(void *argument);
void EnterIdleMotor2(void *argument);
void EnterIdleMotor3(void *argument);
void EnterIdleMotor4(void *argument);
void EnterArmTask(void *argument);
void EnterZeroThrottle(void *argument);
void EnterDShotWrite_Task(void *argument);
void EnterWriteMotor1(void *argument);
void EnterWriteMotor2(void *argument);
void EnterWriteMotor3(void *argument);
void EnterWriteMotor4(void *argument);
void Start_ELRS_Task(void *argument);

/* USER CODE BEGIN PFP */



/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */


/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
	//initialise_monitor_handles();
  /* USER CODE END 1 */

  /* MPU Configuration--------------------------------------------------------*/
  MPU_Config();

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* Configure the peripherals common clocks */
  PeriphCommonClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2C1_Init();
  MX_I2C2_Init();
  MX_ADC3_Init();
  MX_I2C3_Init();
  MX_TIM12_Init();
  MX_UART8_Init();
  MX_SPI1_Init();
  MX_TIM3_Init();
  MX_USB_OTG_FS_PCD_Init();
  MX_I2C4_Init();
  MX_USART2_UART_Init();
  MX_SPI4_Init();
  MX_UART4_Init();
  /* USER CODE BEGIN 2 */
  //MX_USB_OTG_FS_PCD_Init();
//  //-------Fixme checking connections---------
//  uint8_t tx_data = 0xAB;
//  uint8_t rx_data = 0x00;
//
//  HAL_UART_Transmit(&huart2, &tx_data, 1, 100);
//  HAL_UART_Receive(&huart2, &rx_data, 1, 100);
//
//  if (rx_data == 0xAB)
//  {
//      // UART is working
//	  rx_data = 0xAB;
//  }
  //------------------------------------------



//  while(1)
//  {
//	    crsf_poll_test();
//  }

 // MX_I2C4_Init();
 // MX_SPI4_Init();
  /* USER CODE BEGIN 2 */


  /* USER CODE BEGIN 2 */

//    printf("Scanning I2C bus...");
//    HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_SET);

//    HAL_StatusTypeDef result1, result2,result3 ;
//    uint8_t i;
//    for (i=1; i<128; i++)
//    {
//  	 HAL_Delay(5);
//      result1 = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(i<<1), 2, 10);
//      result2 = HAL_I2C_IsDeviceReady(&hi2c2, (uint16_t)(i<<1), 2, 10);
//      result3 = HAL_I2C_IsDeviceReady(&hi2c3, (uint16_t)(i<<1), 2, 10);
//
//
//      if (result1 == HAL_OK || result2 == HAL_OK || result3== HAL_OK  ) // Sensor responded with ACK!
//      {
//          printf("Device found at address: 0x%02X (7-bit) / 0x%02X (8-bit)\r\n", i, i<<1);
//          //HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_RESET);
//      }
//    }
//    printf("Scan complete.\r\n");

 // HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_SET);
 // HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_SET);


/*  if (ICM40609_checkChipID() != 0){
	 // HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_RESET);
  }

  if (ICM40609_Init() != 0){
	// HAL_GPIO_WritePin(GPIOE, GPIO_PIN_3, GPIO_PIN_RESET);
  }

  HAL_Delay(100);*/


  /* USER CODE END 2 */

  /* Init scheduler */
//  osKernelInitialize();
//  /* Create the mutex(es) */
//  /* creation of DShotWrite_Mutex */
//  DShotWrite_MutexHandle = osMutexNew(&DShotWrite_Mutex_attributes);
//
//  /* USER CODE BEGIN RTOS_MUTEX */
//  /* creation of DShot Write Mutex */
// // DShotWrite_MutexHandle = osMutexNew(&DShotWrite_Mutex_attributes);
//  /* USER CODE END RTOS_MUTEX */
//
//  /* Create the semaphores(s) */
//  /* creation of IdleMotor1Sem */
//  IdleMotor1SemHandle = osSemaphoreNew(1, 0, &IdleMotor1Sem_attributes);
//
//  /* creation of IdleMotor2Sem */
//  IdleMotor2SemHandle = osSemaphoreNew(1, 0, &IdleMotor2Sem_attributes);
//
//  /* creation of IdleMotor3Sem */
//  IdleMotor3SemHandle = osSemaphoreNew(1, 0, &IdleMotor3Sem_attributes);
//
//  /* creation of IdleMotor4Sem */
//  IdleMotor4SemHandle = osSemaphoreNew(1, 0, &IdleMotor4Sem_attributes);
//
//  /* creation of ArmSem */
//  ArmSemHandle = osSemaphoreNew(1, 0, &ArmSem_attributes);
//
//  /* creation of ZeroThrottleSem */
//  ZeroThrottleSemHandle = osSemaphoreNew(1, 0, &ZeroThrottleSem_attributes);
//
//  /* creation of QuaternioSem */
//  QuaternioSemHandle = osSemaphoreNew(1, 0, &QuaternioSem_attributes);
//
//  /* USER CODE BEGIN RTOS_SEMAPHORES */
//  /* creation of Idle Motor 1 Sem */
// // IdleMotor1SemHandle = osSemaphoreNew(1, 0, &IdleMotor1Sem_attributes);
//
//  /* creation of Idle Motor 2 Sem */
////  IdleMotor2SemHandle = osSemaphoreNew(1, 0, &IdleMotor2Sem_attributes);
//
//  /* creation of Idle Motor 3 Sem */
// // IdleMotor3SemHandle = osSemaphoreNew(1, 0, &IdleMotor3Sem_attributes);
//
//  /* creation of Idle Motor 4 Sem */
// // IdleMotor4SemHandle = osSemaphoreNew(1, 0, &IdleMotor4Sem_attributes);
//
//  /* creation of Arm Sem */
// // ArmSemHandle = osSemaphoreNew(1, 0, &ArmSem_attributes);
//
//  /* creation of Zero Throttle Sem */
// // ZeroThrottleSemHandle = osSemaphoreNew(1, 0, &ZeroThrottleSem_attributes);
//  /* USER CODE END RTOS_SEMAPHORES */
//
//  /* USER CODE BEGIN RTOS_TIMERS */
//  /* start timers, add new ones, ... */
//  /* USER CODE END RTOS_TIMERS */
//
//  /* Create the queue(s) */
//  /* creation of DShotWrite_Queue */
//  DShotWrite_QueueHandle = osMessageQueueNew (16, sizeof(uint16_t), &DShotWrite_Queue_attributes);
//
//  /* creation of DShotMotor1_Queue */
//  DShotMotor1_QueueHandle = osMessageQueueNew (16, sizeof(uint16_t), &DShotMotor1_Queue_attributes);
//
//  /* creation of DShotMotor2_Queue */
//  DShotMotor2_QueueHandle = osMessageQueueNew (16, sizeof(uint16_t), &DShotMotor2_Queue_attributes);
//
//  /* creation of DShotMotor3_Queue */
//  DShotMotor3_QueueHandle = osMessageQueueNew (16, sizeof(uint16_t), &DShotMotor3_Queue_attributes);
//
//  /* creation of DShotMotor4_Queue */
//  DShotMotor4_QueueHandle = osMessageQueueNew (16, sizeof(uint16_t), &DShotMotor4_Queue_attributes);
//
//  /* USER CODE BEGIN RTOS_QUEUES */
//  /* creation of DShot Write Queue */
// // DShotWrite_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWrite_Queue_attributes);
//
//  /* creation of DShot Write Motor 1 Queue */
// // DShotWriteMotor1_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor1_Queue_attributes);
//
//  /* creation of DShot Write Motor 2 Queue */
// // DShotWriteMotor2_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor2_Queue_attributes);
//
//  /* creation of DShot Write Motor 3 Queue */
// // DShotWriteMotor3_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor3_Queue_attributes);
//
//  /* creation of DShot Write Motor 4 Queue */
// // DShotWriteMotor4_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor4_Queue_attributes);
//  /* USER CODE END RTOS_QUEUES */
//
//  /* Create the thread(s) */
//  /* creation of LEDTask1 */
//  LEDTask1Handle = osThreadNew(StartLEDTask, NULL, &LEDTask1_attributes);
//
//  /* creation of SendComms */
//  SendCommsHandle = osThreadNew(Start_Send_Comms, NULL, &SendComms_attributes);
//
//  /* creation of StreamQuaternio */
//  StreamQuaternioHandle = osThreadNew(Start_StreamQuaternion, NULL, &StreamQuaternio_attributes);
//
//  /* creation of IdleMotor1 */
//  IdleMotor1Handle = osThreadNew(EnterIdleMotor1, NULL, &IdleMotor1_attributes);
//
//  /* creation of IdleMotor2 */
//  IdleMotor2Handle = osThreadNew(EnterIdleMotor2, NULL, &IdleMotor2_attributes);
//
//  /* creation of IdleMotor3 */
//  IdleMotor3Handle = osThreadNew(EnterIdleMotor3, NULL, &IdleMotor3_attributes);
//
//  /* creation of IdleMotor4 */
//  IdleMotor4Handle = osThreadNew(EnterIdleMotor4, NULL, &IdleMotor4_attributes);
//
//  /* creation of Arm_Task */
//  Arm_TaskHandle = osThreadNew(EnterArmTask, NULL, &Arm_Task_attributes);
//
//  /* creation of ZeroThrottle */
//  ZeroThrottleHandle = osThreadNew(EnterZeroThrottle, NULL, &ZeroThrottle_attributes);
//
//  /* creation of DShotWrite_Task */
//  DShotWrite_TaskHandle = osThreadNew(EnterDShotWrite_Task, NULL, &DShotWrite_Task_attributes);
//
//  /* creation of DSWriteMotor1 */
//  DSWriteMotor1Handle = osThreadNew(EnterWriteMotor1, NULL, &DSWriteMotor1_attributes);
//
//  /* creation of DSWriteMotor2 */
//  DSWriteMotor2Handle = osThreadNew(EnterWriteMotor2, NULL, &DSWriteMotor2_attributes);
//
//  /* creation of DSWriteMotor3 */
//  DSWriteMotor3Handle = osThreadNew(EnterWriteMotor3, NULL, &DSWriteMotor3_attributes);
//
//  /* creation of DSWriteMotor4 */
//  DSWriteMotor4Handle = osThreadNew(EnterWriteMotor4, NULL, &DSWriteMotor4_attributes);
//
//  /* creation of ELRS_Comms_Task */
//  ELRS_Comms_TaskHandle = osThreadNew(Start_ELRS_Task, NULL, &ELRS_Comms_Task_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  //osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */

  if (GPS_Init() != 0)
  {
      printf("GPS init failed");
  }
  HAL_Delay(5000);

  //uint8_t test_byte;
  //HAL_StatusTypeDef test_status = HAL_UART_Receive(&huart2, &test_byte, 1, 3000);
  GPS_Data_t fix = {0};
  while (1)
  {
	  GPS_Poll();
	  GPS_Process();

	  if (GPS_GetData(&fix) == 0)
	  {
	      // consumed/cleared by GPS_GetData, so this block only runs on fresh data
	      printf("Lat: %.6f  Lon: %.6f  Alt: %.1fm\r\n",
	             fix.latitude, fix.longitude, fix.altitude);
	      printf("Sats: %d  HDOP: %.1f  Fix: %d\r\n",
	             fix.satellites, fix.hdop, fix.fix_quality);
	      printf("Speed: %.2f m/s  Course: %.1f deg\r\n",
	             fix.speed_mps, fix.course);
	  }
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Supply configuration update enable
  */
  HAL_PWREx_ConfigSupply(PWR_LDO_SUPPLY);

  /** Configure the main internal regulator output voltage
  */
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE0);

  while(!__HAL_PWR_GET_FLAG(PWR_FLAG_VOSRDY)) {}

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI48|RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.HSI48State = RCC_HSI48_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 60;
  RCC_OscInitStruct.PLL.PLLP = 2;
  RCC_OscInitStruct.PLL.PLLQ = 2;
  RCC_OscInitStruct.PLL.PLLR = 2;
  RCC_OscInitStruct.PLL.PLLRGE = RCC_PLL1VCIRANGE_3;
  RCC_OscInitStruct.PLL.PLLVCOSEL = RCC_PLL1VCOWIDE;
  RCC_OscInitStruct.PLL.PLLFRACN = 0;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2
                              |RCC_CLOCKTYPE_D3PCLK1|RCC_CLOCKTYPE_D1PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.SYSCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB3CLKDivider = RCC_APB3_DIV2;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_APB1_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_APB2_DIV2;
  RCC_ClkInitStruct.APB4CLKDivider = RCC_APB4_DIV2;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief Peripherals Common Clock Configuration
  * @retval None
  */
void PeriphCommonClock_Config(void)
{
  RCC_PeriphCLKInitTypeDef PeriphClkInitStruct = {0};

  /** Initializes the peripherals clock
  */
  PeriphClkInitStruct.PeriphClockSelection = RCC_PERIPHCLK_CKPER;
  PeriphClkInitStruct.CkperClockSelection = RCC_CLKPSOURCE_HSI;
  if (HAL_RCCEx_PeriphCLKConfig(&PeriphClkInitStruct) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC3_Init(void)
{

  /* USER CODE BEGIN ADC3_Init 0 */

  /* USER CODE END ADC3_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC3_Init 1 */

  /* USER CODE END ADC3_Init 1 */

  /** Common config
  */
  hadc3.Instance = ADC3;
  hadc3.Init.ClockPrescaler = ADC_CLOCK_ASYNC_DIV1;
  hadc3.Init.Resolution = ADC_RESOLUTION_16B;
  hadc3.Init.ScanConvMode = ADC_SCAN_DISABLE;
  hadc3.Init.EOCSelection = ADC_EOC_SINGLE_CONV;
  hadc3.Init.LowPowerAutoWait = DISABLE;
  hadc3.Init.ContinuousConvMode = DISABLE;
  hadc3.Init.NbrOfConversion = 1;
  hadc3.Init.DiscontinuousConvMode = DISABLE;
  hadc3.Init.ExternalTrigConv = ADC_SOFTWARE_START;
  hadc3.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_NONE;
  hadc3.Init.ConversionDataManagement = ADC_CONVERSIONDATA_DR;
  hadc3.Init.Overrun = ADC_OVR_DATA_PRESERVED;
  hadc3.Init.LeftBitShift = ADC_LEFTBITSHIFT_NONE;
  hadc3.Init.OversamplingMode = DISABLE;
  hadc3.Init.Oversampling.Ratio = 1;
  if (HAL_ADC_Init(&hadc3) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Regular Channel
  */
  sConfig.Channel = ADC_CHANNEL_1;
  sConfig.Rank = ADC_REGULAR_RANK_1;
  sConfig.SamplingTime = ADC_SAMPLETIME_1CYCLE_5;
  sConfig.SingleDiff = ADC_DIFFERENTIAL_ENDED;
  sConfig.OffsetNumber = ADC_OFFSET_NONE;
  sConfig.Offset = 0;
  sConfig.OffsetSignedSaturation = DISABLE;
  if (HAL_ADC_ConfigChannel(&hadc3, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC3_Init 2 */

  /* USER CODE END ADC3_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.Timing = 0x20801542;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c1, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c1, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief I2C2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C2_Init(void)
{

  /* USER CODE BEGIN I2C2_Init 0 */

  /* USER CODE END I2C2_Init 0 */

  /* USER CODE BEGIN I2C2_Init 1 */

  /* USER CODE END I2C2_Init 1 */
  hi2c2.Instance = I2C2;
  hi2c2.Init.Timing = 0x307075B1;
  hi2c2.Init.OwnAddress1 = 0;
  hi2c2.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c2.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c2.Init.OwnAddress2 = 0;
  hi2c2.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c2.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c2.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c2) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c2, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c2, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C2_Init 2 */

  /* USER CODE END I2C2_Init 2 */

}

/**
  * @brief I2C3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C3_Init(void)
{

  /* USER CODE BEGIN I2C3_Init 0 */

  /* USER CODE END I2C3_Init 0 */

  /* USER CODE BEGIN I2C3_Init 1 */

  /* USER CODE END I2C3_Init 1 */
  hi2c3.Instance = I2C3;
  hi2c3.Init.Timing = 0x307075B1;
  hi2c3.Init.OwnAddress1 = 0;
  hi2c3.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c3.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c3.Init.OwnAddress2 = 0;
  hi2c3.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c3.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c3.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c3) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c3, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C3_Init 2 */

  /* USER CODE END I2C3_Init 2 */

}

/**
  * @brief I2C4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C4_Init(void)
{

  /* USER CODE BEGIN I2C4_Init 0 */

  /* USER CODE END I2C4_Init 0 */

  /* USER CODE BEGIN I2C4_Init 1 */

  /* USER CODE END I2C4_Init 1 */
  hi2c4.Instance = I2C4;
  hi2c4.Init.Timing = 0x307075B1;
  hi2c4.Init.OwnAddress1 = 0;
  hi2c4.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c4.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c4.Init.OwnAddress2 = 0;
  hi2c4.Init.OwnAddress2Masks = I2C_OA2_NOMASK;
  hi2c4.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c4.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c4) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Analogue filter
  */
  if (HAL_I2CEx_ConfigAnalogFilter(&hi2c4, I2C_ANALOGFILTER_ENABLE) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure Digital filter
  */
  if (HAL_I2CEx_ConfigDigitalFilter(&hi2c4, 0) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C4_Init 2 */

  /* USER CODE END I2C4_Init 2 */

}

/**
  * @brief SPI1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI1_Init(void)
{

  /* USER CODE BEGIN SPI1_Init 0 */

  /* USER CODE END SPI1_Init 0 */

  /* USER CODE BEGIN SPI1_Init 1 */

  /* USER CODE END SPI1_Init 1 */
  /* SPI1 parameter configuration*/
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_4BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 0x0;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  hspi1.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  hspi1.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  hspi1.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi1.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi1.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi1.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  hspi1.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi1.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_DISABLE;
  hspi1.Init.IOSwap = SPI_IO_SWAP_DISABLE;
  if (HAL_SPI_Init(&hspi1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI1_Init 2 */

  /* USER CODE END SPI1_Init 2 */

}

/**
  * @brief SPI4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_SPI4_Init(void)
{

  /* USER CODE BEGIN SPI4_Init 0 */

  /* USER CODE END SPI4_Init 0 */

  /* USER CODE BEGIN SPI4_Init 1 */

  /* USER CODE END SPI4_Init 1 */
  /* SPI4 parameter configuration*/
  hspi4.Instance = SPI4;
  hspi4.Init.Mode = SPI_MODE_MASTER;
  hspi4.Init.Direction = SPI_DIRECTION_2LINES;
  hspi4.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi4.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi4.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi4.Init.NSS = SPI_NSS_SOFT;
  hspi4.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi4.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi4.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi4.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi4.Init.CRCPolynomial = 0x0;
  hspi4.Init.NSSPMode = SPI_NSS_PULSE_ENABLE;
  hspi4.Init.NSSPolarity = SPI_NSS_POLARITY_LOW;
  hspi4.Init.FifoThreshold = SPI_FIFO_THRESHOLD_01DATA;
  hspi4.Init.TxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi4.Init.RxCRCInitializationPattern = SPI_CRC_INITIALIZATION_ALL_ZERO_PATTERN;
  hspi4.Init.MasterSSIdleness = SPI_MASTER_SS_IDLENESS_00CYCLE;
  hspi4.Init.MasterInterDataIdleness = SPI_MASTER_INTERDATA_IDLENESS_00CYCLE;
  hspi4.Init.MasterReceiverAutoSusp = SPI_MASTER_RX_AUTOSUSP_DISABLE;
  hspi4.Init.MasterKeepIOState = SPI_MASTER_KEEP_IO_STATE_DISABLE;
  hspi4.Init.IOSwap = SPI_IO_SWAP_DISABLE;
  if (HAL_SPI_Init(&hspi4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN SPI4_Init 2 */

  /* USER CODE END SPI4_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 399;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim3, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_3) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_ConfigChannel(&htim3, &sConfigOC, TIM_CHANNEL_4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */
  HAL_TIM_MspPostInit(&htim3);

}

/**
  * @brief TIM12 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM12_Init(void)
{

  /* USER CODE BEGIN TIM12_Init 0 */

  /* USER CODE END TIM12_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM12_Init 1 */

  /* USER CODE END TIM12_Init 1 */
  htim12.Instance = TIM12;
  htim12.Init.Prescaler = 0;
  htim12.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim12.Init.Period = 65535;
  htim12.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim12.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim12) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim12, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim12, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM12_Init 2 */

  /* USER CODE END TIM12_Init 2 */

}

/**
  * @brief UART4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_UART4_Init(void)
{

  /* USER CODE BEGIN UART4_Init 0 */

  /* USER CODE END UART4_Init 0 */

  /* USER CODE BEGIN UART4_Init 1 */

  /* USER CODE END UART4_Init 1 */
  huart4.Instance = UART4;
  huart4.Init.BaudRate = 115200;
  huart4.Init.WordLength = UART_WORDLENGTH_8B;
  huart4.Init.StopBits = UART_STOPBITS_1;
  huart4.Init.Parity = UART_PARITY_NONE;
  huart4.Init.Mode = UART_MODE_TX_RX;
  huart4.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart4.Init.OverSampling = UART_OVERSAMPLING_16;
  huart4.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart4.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart4.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart4) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart4, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart4, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart4) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN UART4_Init 2 */

  /* USER CODE END UART4_Init 2 */

}

/**
  * @brief UART8 Initialization Function
  * @param None
  * @retval None
  */
static void MX_UART8_Init(void)
{

  /* USER CODE BEGIN UART8_Init 0 */

  /* USER CODE END UART8_Init 0 */

  /* USER CODE BEGIN UART8_Init 1 */

  /* USER CODE END UART8_Init 1 */
  huart8.Instance = UART8;
  huart8.Init.BaudRate = 115200;
  huart8.Init.WordLength = UART_WORDLENGTH_8B;
  huart8.Init.StopBits = UART_STOPBITS_1;
  huart8.Init.Parity = UART_PARITY_NONE;
  huart8.Init.Mode = UART_MODE_TX_RX;
  huart8.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart8.Init.OverSampling = UART_OVERSAMPLING_16;
  huart8.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart8.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart8.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart8, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart8, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart8) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN UART8_Init 2 */

  /* USER CODE END UART8_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */
	__HAL_RCC_USART2_CLK_ENABLE();

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 9600;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  huart2.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  huart2.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  huart2.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetTxFifoThreshold(&huart2, UART_TXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_SetRxFifoThreshold(&huart2, UART_RXFIFO_THRESHOLD_1_8) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_UARTEx_DisableFifoMode(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * @brief USB_OTG_FS Initialization Function
  * @param None
  * @retval None
  */
static void MX_USB_OTG_FS_PCD_Init(void)
{

  /* USER CODE BEGIN USB_OTG_FS_Init 0 */

  /* USER CODE END USB_OTG_FS_Init 0 */

  /* USER CODE BEGIN USB_OTG_FS_Init 1 */

  /* USER CODE END USB_OTG_FS_Init 1 */
  hpcd_USB_OTG_FS.Instance = USB_OTG_FS;
  hpcd_USB_OTG_FS.Init.dev_endpoints = 9;
  hpcd_USB_OTG_FS.Init.speed = PCD_SPEED_FULL;
  hpcd_USB_OTG_FS.Init.dma_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.phy_itface = PCD_PHY_EMBEDDED;
  hpcd_USB_OTG_FS.Init.Sof_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.low_power_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.lpm_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.battery_charging_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.vbus_sensing_enable = DISABLE;
  hpcd_USB_OTG_FS.Init.use_dedicated_ep1 = DISABLE;
  if (HAL_PCD_Init(&hpcd_USB_OTG_FS) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USB_OTG_FS_Init 2 */

  /* USER CODE END USB_OTG_FS_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();
  __HAL_RCC_DMA2_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream0_IRQn);
  /* DMA1_Stream1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream1_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream1_IRQn);
  /* DMA1_Stream2_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream2_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream2_IRQn);
  /* DMA1_Stream3_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream3_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream3_IRQn);
  /* DMA2_Stream0_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA2_Stream0_IRQn, 5, 0);
  HAL_NVIC_EnableIRQ(DMA2_Stream0_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_10|GPIO_PIN_11
                          |SPI4_CS_Pin_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPS_RST_GPIO_Port, GPS_RST_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pins : PE2 PE3 PE10 PE11
                           SPI4_CS_Pin_Pin */
  GPIO_InitStruct.Pin = GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_10|GPIO_PIN_11
                          |SPI4_CS_Pin_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pin : PB2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF7_SPI3;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : GPS_RST_Pin */
  GPIO_InitStruct.Pin = GPS_RST_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPS_RST_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pins : PB3 PB4 */
  GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF6_SPI3;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/* USER CODE BEGIN Header_StartLEDTask */
/**
  * @brief  Function implementing the LEDTask1 thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_StartLEDTask */
void StartLEDTask(void *argument)
{
  /* USER CODE BEGIN 5 */
  /* Infinite loop */

  for(;;)
  {
	  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_SET);
	  osDelay(1000);
	  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_RESET);
	  osDelay(1000);


  }
  /* USER CODE END 5 */
}

/* USER CODE BEGIN Header_Start_Send_Comms */
/**
* @brief Function implementing the SendComms thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Start_Send_Comms */
void Start_Send_Comms(void *argument)
{
  /* USER CODE BEGIN Start_Send_Comms */
  /* Infinite loop */

  tusb_rhport_init_t dev_init = {
	.role = TUSB_ROLE_DEVICE,
	.speed = TUSB_SPEED_AUTO
  };

  //MX_USB_OTG_FS_PCD_Init();
  tusb_init(0, &dev_init);
  for(;;)
  {

	tud_task(); //required to be called periodically for TinyUSB
	osDelay(1);


  }
  /* USER CODE END Start_Send_Comms */
}

/* USER CODE BEGIN Header_Start_StreamQuaternion */
/**
* @brief Function implementing the StreamQuaternio thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Start_StreamQuaternion */
void Start_StreamQuaternion(void *argument)
{
  /* USER CODE BEGIN Start_StreamQuaternion */
  /* Infinite loop */

    float q[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    float qSmoothed[4] = {1.0f, 0.0f, 0.0f, 0.0f};
    float roll, pitch, yaw;
    uint32_t lastTick = HAL_GetTick();
    char buf[16];

  //create the object for the response
  cJSON *ResponseJSON;
  for(;;)
  {
	//wait on semaphore
    osSemaphoreAcquire(QuaternioSemHandle, osWaitForever);
    alignQuaternionToGravity(q);
    lastTick = HAL_GetTick();

    while(1)
    {

    	//If the streaming state is set to not stream stop the stream
    	if(USBComms_GetStreamingState() == e_NotStreaming)
    	{
    		break;
    	}

        //HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_SET);

    	//Create the overall JSON object
    	ResponseJSON = cJSON_CreateObject();

		cJSON_AddStringToObject(ResponseJSON, "name", "QuaternionValues");

		//create the JSON object that will hold all the data
		cJSON* QuaternionJSON = cJSON_CreateObject();

		//Create a JSON object for all the numbers to be used
        int16_t raw[7] = {0};
        float imuData[7] = {0};

        uint32_t now = HAL_GetTick();
        float dt = (now - lastTick) / 1000.0f;
        if (dt <= 0.0f) dt = 0.001f;
        lastTick = now;

        if (resetQuatFlag)
        {
            HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_RESET);
            alignQuaternionToGravity(q);
            alignQuaternionToGravity(qSmoothed);
            lastTick = HAL_GetTick();
            resetQuatFlag = 0;
        }

        IMU_ReadDataDirect(raw);
        IMU_ScaleData(raw, imuData);

        float gx_rad = imuData[3] * (M_PI / 180.0f);
        float gy_rad = imuData[4] * (M_PI / 180.0f);
        float gz_rad = imuData[5] * (M_PI / 180.0f);

		madgwickUpdateIMU(q, gx_rad , gy_rad, gz_rad, imuData[0], imuData[1], imuData[2], 0.25f, dt);
		slerpQuaternion(qSmoothed, q, 0.3f, qSmoothed);

		quatToEuler(qSmoothed, &roll,  &pitch,  &yaw);

		float roll_deg  = roll  * (180.0f / M_PI);
		float pitch_deg = pitch * (180.0f / M_PI);
		float yaw_deg   = yaw   * (180.0f / M_PI);

		//limit output to only have 4 decimal places and be a float
		snprintf(buf, sizeof(buf), "%.4f", -qSmoothed[0]);
		cJSON* QuaternionWValue = cJSON_CreateRaw(buf);

		snprintf(buf, sizeof(buf), "%.4f", qSmoothed[1]);
		cJSON* QuaternionXValue = cJSON_CreateRaw(buf);

		snprintf(buf, sizeof(buf), "%.4f", qSmoothed[2]);
		cJSON* QuaternionYValue = cJSON_CreateRaw(buf);

		snprintf(buf, sizeof(buf), "%.4f", -qSmoothed[3]);
		cJSON* QuaternionZValue = cJSON_CreateRaw(buf);


		snprintf(buf, sizeof(buf), "%.2f", roll_deg);
		cJSON* RollValue = cJSON_CreateRaw(buf);

		snprintf(buf, sizeof(buf), "%.2f", pitch_deg);
		cJSON* PitchValue = cJSON_CreateRaw(buf);

		snprintf(buf, sizeof(buf), "%.2f", yaw_deg);
		cJSON* YawValue = cJSON_CreateRaw(buf);

		cJSON* HeadingValue = cJSON_CreateNumber(10.05);//  FIXME MAG STUFF

		//Add each number with a name to the JSON that holds all the data
		cJSON_AddItemToObject(QuaternionJSON, "W", QuaternionWValue);
		cJSON_AddItemToObject(QuaternionJSON, "X", QuaternionXValue);
		cJSON_AddItemToObject(QuaternionJSON, "Y", QuaternionYValue);
		cJSON_AddItemToObject(QuaternionJSON, "Z", QuaternionZValue);
		cJSON_AddItemToObject(QuaternionJSON, "Roll", RollValue);
		cJSON_AddItemToObject(QuaternionJSON, "Pitch", PitchValue);
		cJSON_AddItemToObject(QuaternionJSON, "Yaw", YawValue);
		cJSON_AddItemToObject(QuaternionJSON, "Heading", HeadingValue);
		cJSON_AddItemToObject(ResponseJSON, "Quaternions", QuaternionJSON);

		//Send the Quaternion values over COM port 2
		USBComms_SendQuaterions(ResponseJSON);
        //HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2, GPIO_PIN_RESET);
		osDelay(60); //can not be less than 20 (found in testing)
    }
  }
  /* USER CODE END Start_StreamQuaternion */
}

/* USER CODE BEGIN Header_EnterIdleMotor1 */
/**
* @brief Function implementing the IdleMotor1 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterIdleMotor1 */
void EnterIdleMotor1(void *argument)
{
  /* USER CODE BEGIN EnterIdleMotor1 */
  /* Infinite loop */

  for(;;)
  {
	  osSemaphoreAcquire(IdleMotor1SemHandle, osWaitForever);

	  	  while(1)
	  	  {
	  		  // if idle disabled, don't idle the motors
	  		  // if the drone isn't armed, don't idle the motors
	  		  if(dshot_get_idle_motor_one_enabled() == IDLE_DISABLED && dshot_get_armed() == true)
	  		  {
	  			  break;
	  		  }

	  		  dshot_idle_motor_one();
	  		  osDelay(60);
	  	  }

  }
  /* USER CODE END EnterIdleMotor1 */
}

/* USER CODE BEGIN Header_EnterIdleMotor2 */
/**
* @brief Function implementing the IdleMotor2 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterIdleMotor2 */
void EnterIdleMotor2(void *argument)
{
  /* USER CODE BEGIN EnterIdleMotor2 */
  /* Infinite loop */

  for(;;)
  {
	  osSemaphoreAcquire(IdleMotor2SemHandle, osWaitForever);

		  while(1)
		  {
			  // if idle disabled, don't idle the motors
			  // if the drone isn't armed, don't idle the motors
			  if(dshot_get_idle_motor_two_enabled() == IDLE_DISABLED && dshot_get_armed() == true)
			  {
				  break;
			  }

			  dshot_idle_motor_two();
			  osDelay(60);
		  }

  }
  /* USER CODE END EnterIdleMotor2 */
}

/* USER CODE BEGIN Header_EnterIdleMotor3 */
/**
* @brief Function implementing the IdleMotor3 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterIdleMotor3 */
void EnterIdleMotor3(void *argument)
{
  /* USER CODE BEGIN EnterIdleMotor3 */
  /* Infinite loop */
  for(;;)
  {
	  osSemaphoreAcquire(IdleMotor3SemHandle, osWaitForever);

	  while(1)
	  {
		  // if idle disabled, don't idle the motors
		  // if the drone isn't armed, don't idle the motors
		  if(dshot_get_idle_motor_three_enabled() == IDLE_DISABLED && dshot_get_armed() == true)
		  {
			  break;
		  }

		  dshot_idle_motor_three();
		  osDelay(60);
	  }


  }
  /* USER CODE END EnterIdleMotor3 */
}

/* USER CODE BEGIN Header_EnterIdleMotor4 */
/**
* @brief Function implementing the IdleMotor4 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterIdleMotor4 */
void EnterIdleMotor4(void *argument)
{
  /* USER CODE BEGIN EnterIdleMotor4 */
  /* Infinite loop */

  for(;;)
  {
	  osSemaphoreAcquire(IdleMotor4SemHandle, osWaitForever);

	  while(1)
	  {
		  // if idle disabled, don't idle the motors
		  // if the drone isn't armed, don't idle the motors
		  if(dshot_get_idle_motor_four_enabled() == IDLE_DISABLED && dshot_get_armed() == true)
		  {
			  break;
		  }

		  dshot_idle_motor_four();
		  osDelay(60);
	  }

  }
  /* USER CODE END EnterIdleMotor4 */
}

/* USER CODE BEGIN Header_EnterArmTask */
/**
* @brief Function implementing the Arm_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterArmTask */
void EnterArmTask(void *argument)
{
  /* USER CODE BEGIN EnterArmTask */
  /* Infinite loop */
	dshot_init(DSHOT600);
  for(;;)
  {
	  osSemaphoreAcquire(ArmSemHandle, osWaitForever);
	  arm();
  }
  /* USER CODE END EnterArmTask */
}

/* USER CODE BEGIN Header_EnterZeroThrottle */
/**
* @brief Function implementing the ZeroThrottle thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterZeroThrottle */
void EnterZeroThrottle(void *argument)
{
  /* USER CODE BEGIN EnterZeroThrottle */
  /* Infinite loop */
  for(;;)
  {
	  osSemaphoreAcquire(ZeroThrottleSemHandle, osWaitForever);
	  zero_throttle();

  }
  /* USER CODE END EnterZeroThrottle */
}

/* USER CODE BEGIN Header_EnterDShotWrite_Task */
/**
* @brief Function implementing the DShotWrite_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterDShotWrite_Task */
void EnterDShotWrite_Task(void *argument)
{
  /* USER CODE BEGIN EnterDShotWrite_Task */
  /* Infinite loop */

  for(;;)
  {
	  // write to the motors
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWrite_QueueHandle, &throttle_value, NULL, osWaitForever);
	  uint16_t throttle[] = {throttle_value, throttle_value, throttle_value, throttle_value};
	  dshot_write(throttle);
	  osDelay(10); //temporary

  }
  /* USER CODE END EnterDShotWrite_Task */
}

/* USER CODE BEGIN Header_EnterWriteMotor1 */
/**
* @brief Function implementing the DSWriteMotor1 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterWriteMotor1 */
void EnterWriteMotor1(void *argument)
{
  /* USER CODE BEGIN EnterWriteMotor1 */
  /* Infinite loop */

  for(;;)
  {
	  // write to the motor 1
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotMotor1_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_one(throttle_value);

  }
  /* USER CODE END EnterWriteMotor1 */
}

/* USER CODE BEGIN Header_EnterWriteMotor2 */
/**
* @brief Function implementing the DSWriteMotor2 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterWriteMotor2 */
void EnterWriteMotor2(void *argument)
{
  /* USER CODE BEGIN EnterWriteMotor2 */
  /* Infinite loop */

  for(;;)
  {
	  // write to the motor 2
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotMotor2_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_two(throttle_value);

  }
  /* USER CODE END EnterWriteMotor2 */
}

/* USER CODE BEGIN Header_EnterWriteMotor3 */
/**
* @brief Function implementing the DSWriteMotor3 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterWriteMotor3 */
void EnterWriteMotor3(void *argument)
{
  /* USER CODE BEGIN EnterWriteMotor3 */
  /* Infinite loop */

  for(;;)
  {
	  // write to the motor 3
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotMotor3_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_three(throttle_value);

  }
  /* USER CODE END EnterWriteMotor3 */
}

/* USER CODE BEGIN Header_EnterWriteMotor4 */
/**
* @brief Function implementing the DSWriteMotor4 thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_EnterWriteMotor4 */
void EnterWriteMotor4(void *argument)
{
  /* USER CODE BEGIN EnterWriteMotor4 */
  /* Infinite loop */

  for(;;)
  {
	  // write to the motor 4
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotMotor4_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_four(throttle_value);

  }
  /* USER CODE END EnterWriteMotor4 */
}

/* USER CODE BEGIN Header_Start_ELRS_Task */
/**
* @brief Function implementing the ELRS_Comms_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Start_ELRS_Task */
void Start_ELRS_Task(void *argument)
{
  /* USER CODE BEGIN Start_ELRS_Task */
  /* Infinite loop */
	crsf_uart_init(); //DO NOT UNCOMMENT THIS LINE NO MATTER WHAT IT SAYS
	extern crsf_channels_t crsf_channels;
	uint8_t byte;
	uint16_t throttle = 0, roll = 0, pitch = 0, yaw = 0;

	for(;;)
	{
		HAL_GPIO_TogglePin(GPIOE, GPIO_PIN_3);
		if (HAL_UART_Receive_DMA(&huart2, &byte, 1) == HAL_OK)
		{
			crsf_parse_byte(byte);
		}

		if (crsf_channels.updated)
		{
			crsf_channels.updated = 0;

			throttle = crsf_channels.ch[2];
			roll     = crsf_channels.ch[0];
			pitch    = crsf_channels.ch[1];
			yaw      = crsf_channels.ch[3];

			throttle = 2 * throttle - 1952;
			dshot_switch_idle_motors(IDLE_DISABLED);
			osMessageQueuePut(DShotWrite_QueueHandle, &throttle, 0, 0);
		}
			osDelay(10);
	}
  /* USER CODE END Start_ELRS_Task */
}

 /* MPU Configuration */

void MPU_Config(void)
{
  MPU_Region_InitTypeDef MPU_InitStruct = {0};

  /* Disables the MPU */
  HAL_MPU_Disable();

  /** Initializes and configures the Region and the memory to be protected
  */
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER0;
  MPU_InitStruct.BaseAddress = 0x0;
  MPU_InitStruct.Size = MPU_REGION_SIZE_4GB;
  MPU_InitStruct.SubRegionDisable = 0x87;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL0;
  MPU_InitStruct.AccessPermission = MPU_REGION_NO_ACCESS;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_DISABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_SHAREABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;

  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  /* Enables the MPU */
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);

}

/**
  * @brief  Period elapsed callback in non blocking mode
  * @note   This function is called  when TIM8 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM8)
  {
    HAL_IncTick();
  }
  /* USER CODE BEGIN Callback 1 */

  /* USER CODE END Callback 1 */
}

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
