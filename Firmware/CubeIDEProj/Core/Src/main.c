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
#include "ICM40609.h"
#include "BNO055.h"
#include "quaternionHelpers.h"#include "tusb.h"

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
I2C_HandleTypeDef hi2c4;

SPI_HandleTypeDef hspi1;
SPI_HandleTypeDef hspi4;

TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim12;
DMA_HandleTypeDef hdma_tim3_ch1;
DMA_HandleTypeDef hdma_tim3_ch2;
DMA_HandleTypeDef hdma_tim3_ch3;
DMA_HandleTypeDef hdma_tim3_ch4;

UART_HandleTypeDef huart8;

PCD_HandleTypeDef hpcd_USB_OTG_FS;
UART_HandleTypeDef huart2;

/* Definitions for LEDTask1 */
osThreadId_t LEDTask1Handle;
const osThreadAttr_t LEDTask1_attributes = {
  .name = "LEDTask1",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityLow,
};
/* Definitions for BMI_Task */
osThreadId_t BMI_TaskHandle;
const osThreadAttr_t BMI_Task_attributes = {
  .name = "BMI_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for SendComms */
osThreadId_t SendCommsHandle;
const osThreadAttr_t SendComms_attributes = {
  .name = "SendComms",
  .stack_size = 1024 * 4,
  .priority = (osPriority_t) osPriorityAboveNormal1,
};
/* Definitions for StreamQuaternio */
osThreadId_t StreamQuaternioHandle;
const osThreadAttr_t StreamQuaternio_attributes = {
  .name = "StreamQuaternio",
  .stack_size = 256 * 4,
  .priority = (osPriority_t) osPriorityNormal1,
};
/* Definitions for QuaternionSem */
osSemaphoreId_t QuaternionSemHandle;
const osSemaphoreAttr_t QuaternionSem_attributes = {
  .name = "QuaternionSem"
};
/* Definition for IdleMotor1Sem */
osSemaphoreId_t IdleMotor1SemHandle;
const osSemaphoreAttr_t IdleMotor1Sem_attributes = {
  .name = "IdleMotor1Sem"
};
/* Definitions for IdleMotor1 */
osThreadId_t IdleMotor1Handle;
const osThreadAttr_t IdleMotor1Handle_attributes = {
  .name = "IdleMotor1",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definition for IdleMotor2Sem */
osSemaphoreId_t IdleMotor2SemHandle;
const osSemaphoreAttr_t IdleMotor2Sem_attributes = {
  .name = "IdleMotor2Sem"
};
/* Definitions for IdleMotor2 */
osThreadId_t IdleMotor2Handle;
const osThreadAttr_t IdleMotor2Handle_attributes = {
  .name = "IdleMotor2",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definition for IdleMotor3Sem */
osSemaphoreId_t IdleMotor3SemHandle;
const osSemaphoreAttr_t IdleMotor3Sem_attributes = {
  .name = "IdleMotor3Sem"
};
/* Definitions for IdleMotor3 */
osThreadId_t IdleMotor3Handle;
const osThreadAttr_t IdleMotor3Handle_attributes = {
  .name = "IdleMotor3",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definition for IdleMotor4Sem */
osSemaphoreId_t IdleMotor4SemHandle;
const osSemaphoreAttr_t IdleMotor4Sem_attributes = {
  .name = "IdleMotor4Sem"
};
/* Definitions for IdleMotor4 */
osThreadId_t IdleMotor4Handle;
const osThreadAttr_t IdleMotor4Handle_attributes = {
  .name = "IdleMotor4",
  .stack_size = 512 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definition for ArmSem */
osSemaphoreId_t ArmSemHandle;
const osSemaphoreAttr_t ArmSem_attributes = {
  .name = "ArmSem"
};
/* Definitions for Arm_Task */
osThreadId_t Arm_TaskHandle;
const osThreadAttr_t Arm_Task_attributes = {
  .name = "Arm_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definition for Zero Throttle Sem */
osSemaphoreId_t ZeroThrottleSemHandle;
const osSemaphoreAttr_t ZeroThrottleSem_attributes = {
  .name = "ZeroThrottleSem"
};
/* Definitions for ZeroThrottle_Task */
osThreadId_t ZeroThrottle_TaskHandle;
const osThreadAttr_t ZeroThrottle_Task_attributes = {
  .name = "ZeroThrottle_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWrite_Queue */
osMessageQueueId_t DShotWrite_QueueHandle;
const osMessageQueueAttr_t DShotWrite_Queue_attributes = {
  .name = "DShotWrite_Queue"
};
/* Definitions for DShotWrite_Task */
osThreadId_t DShotWrite_TaskHandle;
const osThreadAttr_t DShotWrite_Task_attributes = {
  .name = "DShotWrite_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWriteMotor1_Queue */
osMessageQueueId_t DShotWriteMotor1_QueueHandle;
const osMessageQueueAttr_t DShotWriteMotor1_Queue_attributes = {
  .name = "DShotWriteMotor1_Queue"
};
/* Definitions for DShotWriteMotor1_Task */
osThreadId_t DShotWriteMotor1_TaskHandle;
const osThreadAttr_t DShotWriteMotor1_Task_attributes = {
  .name = "DShotWriteMotor1_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWriteMotor2_Queue */
osMessageQueueId_t DShotWriteMotor2_QueueHandle;
const osMessageQueueAttr_t DShotWriteMotor2_Queue_attributes = {
  .name = "DShotWriteMotor2_Queue"
};
/* Definitions for DShotWriteMotor2_Task */
osThreadId_t DShotWriteMotor2_TaskHandle;
const osThreadAttr_t DShotWriteMotor2_Task_attributes = {
  .name = "DShotWriteMotor2_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWriteMotor3_Queue */
osMessageQueueId_t DShotWriteMotor3_QueueHandle;
const osMessageQueueAttr_t DShotWriteMotor3_Queue_attributes = {
  .name = "DShotWriteMotor3_Queue"
};
/* Definitions for DShotWriteMotor3_Task */
osThreadId_t DShotWriteMotor3_TaskHandle;
const osThreadAttr_t DShotWriteMotor3_Task_attributes = {
  .name = "DShotWriteMotor3_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWriteMotor4_Queue */
osMessageQueueId_t DShotWriteMotor4_QueueHandle;
const osMessageQueueAttr_t DShotWriteMotor4_Queue_attributes = {
  .name = "DShotWriteMotor4_Queue"
};
/* Definitions for DShotWriteMotor4_Task */
osThreadId_t DShotWriteMotor4_TaskHandle;
const osThreadAttr_t DShotWriteMotor4_Task_attributes = {
  .name = "DShotWriteMotor4_Task",
  .stack_size = 128 * 4,
  .priority = (osPriority_t) osPriorityNormal,
};
/* Definitions for DShotWrite_Mutex */
osMessageQueueId_t DShotWrite_MutexHandle;
const osMutexAttr_t DShotWrite_Mutex_attributes = {
  .name = "DShotWrite_Mutex",
};

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
void PeriphCommonClock_Config(void);
static void MPU_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_I2C2_Init(void);
static void MX_ADC3_Init(void);
static void MX_TIM12_Init(void);
static void MX_UART8_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_SPI4_Init(void);
static void MX_I2C4_Init(void);
static void MX_I2C1_Init(void);
static void MX_SPI1_Init(void);
static void MX_USB_OTG_FS_PCD_Init(void);
static void MX_TIM3_Init(void);
void Start_Arm_Task(void *argument);
void Start_BMI_Task(void *argument);
void Start_Send_Comms(void *argument);
void Start_Idle_Motor1_Task(void *argument);
void Start_Idle_Motor2_Task(void *argument);
void Start_Idle_Motor3_Task(void *argument);
void Start_Idle_Motor4_Task(void *argument);
void Start_Zero_Throttle_Task(void *argument);
void Start_DShot_Write_Task(void *argument);
void Start_DShot_Write_Motor1_Task(void *argument);
void Start_DShot_Write_Motor2_Task(void *argument);
void Start_DShot_Write_Motor3_Task(void *argument);
void Start_DShot_Write_Motor4_Task(void *argument);
void Start_StreamQuaternion(void *argument);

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
  MX_I2C2_Init();
  MX_ADC3_Init();
  MX_TIM12_Init();
  MX_UART8_Init();
  MX_USART2_UART_Init();
  MX_SPI4_Init();
  MX_I2C4_Init();
  MX_I2C1_Init();
  MX_SPI1_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */

  MX_USB_OTG_FS_PCD_Init();
  /* USER CODE BEGIN 2 */
 // MX_USB_DEVICE_Init();

//  printf("Scanning I2C bus...");
//  HAL_StatusTypeDef result;
//  uint8_t i;
//  for (i=1; i<128; i++)
//  {
//	 HAL_Delay(5);
//    result = HAL_I2C_IsDeviceReady(&hi2c1, (uint16_t)(i<<1), 2, 10);
//
//    if (result == HAL_OK) // Sensor responded with ACK!
//    {
//        printf("Device found at address: 0x%02X (7-bit) / 0x%02X (8-bit)\r\n", i, i<<1);
//    }
//  }
//  printf("Scan complete.\r\n");

if (ICM40609_checkChipID() != 0){
	printf("error");
}

if (ICM40609_Init() != 0){
	printf("error");
}

if (BNO055_checkChipID() != 0){
	printf("error");
}


if (BNO055_Quat_Init() != 0){
	printf("error");
}

int16_t raw[7] = {0};
float imuData[7] = {0};
//uint8_t buf[6];
//int16_t mx,my,mz;
//float BNO_mx, BNO_my, BNO_mz;
float gx_rad, gy_rad, gz_rad;
float q[4];
float roll, pitch, yaw;
float bno_roll, bno_pitch, bno_yaw;
int16_t bno_quat_raw[4];
float bno_quat[4];
initQuaternion(q);
uint32_t lastTick = HAL_GetTick();


while (1)
{
	//timing for quat
    uint32_t now = HAL_GetTick();
    float dt = (now - lastTick) / 1000.0f;
    lastTick = now;

    //get ICM accel and gyro
	uint8_t status = ICM40609_readByte(INT_STATUS);
	if (status & 0x08)  // DATA_RDY_INT
	{
	    IMU_ReadDataDirect(raw);
		IMU_ScaleData(raw, imuData);
	}

	//switch from deg to rad
     gx_rad = imuData[3] * (M_PI / 180.0f);
     gy_rad = imuData[4] * (M_PI / 180.0f);
     gz_rad = imuData[5] * (M_PI / 180.0f);

     madgwickUpdateIMU(q, gx_rad, gy_rad, gz_rad, imuData[0], imuData[1], imuData[2], 0.1f, dt);

     //read mag
//    BNO055_ReadBytes(0x0E, buf, 6);
//     mx = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);
//     my = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);
//     mz = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);
//
//     BNO_mx = mx / 16.0f;
//     BNO_my = my / 16.0f;
//     BNO_mz = mz / 16.0f;

     quatToEuler(q, &roll, &pitch, &yaw);

     // --- BNO quaternion ---
     BNO055_ReadQuaternion(bno_quat_raw);
     BNO055_ScaleQuat(bno_quat_raw, bno_quat);
     quatToEuler(bno_quat, &bno_roll, &bno_pitch, &bno_yaw);

    HAL_Delay(100);
}
  /* USER CODE END 2 */

  /* Init scheduler */
  osKernelInitialize();

  /* USER CODE BEGIN RTOS_MUTEX */
  /* creation of DShot Write Mutex */
  DShotWrite_MutexHandle = osMutexNew(&DShotWrite_Mutex_attributes);
  /* USER CODE END RTOS_MUTEX */

  /* Create the semaphores(s) */
  /* creation of QuaternionSem */
  QuaternionSemHandle = osSemaphoreNew(1, 0, &QuaternionSem_attributes);

  /* USER CODE BEGIN RTOS_SEMAPHORES */
  /* creation of Idle Motor 1 Sem */
  IdleMotor1SemHandle = osSemaphoreNew(1, 0, &IdleMotor1Sem_attributes);

  /* creation of Idle Motor 2 Sem */
  IdleMotor2SemHandle = osSemaphoreNew(1, 0, &IdleMotor2Sem_attributes);

  /* creation of Idle Motor 3 Sem */
  IdleMotor3SemHandle = osSemaphoreNew(1, 0, &IdleMotor3Sem_attributes);

  /* creation of Idle Motor 4 Sem */
  IdleMotor4SemHandle = osSemaphoreNew(1, 0, &IdleMotor4Sem_attributes);

  /* creation of Arm Sem */
  ArmSemHandle = osSemaphoreNew(1, 0, &ArmSem_attributes);

  /* creation of Zero Throttle Sem */
  ZeroThrottleSemHandle = osSemaphoreNew(1, 0, &ZeroThrottleSem_attributes);
  /* USER CODE END RTOS_SEMAPHORES */

  /* USER CODE BEGIN RTOS_TIMERS */
  /* start timers, add new ones, ... */
  /* USER CODE END RTOS_TIMERS */

  /* USER CODE BEGIN RTOS_QUEUES */
  /* creation of DShot Write Queue */
  DShotWrite_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWrite_Queue_attributes);

  /* creation of DShot Write Motor 1 Queue */
  DShotWriteMotor1_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor1_Queue_attributes);

  /* creation of DShot Write Motor 2 Queue */
  DShotWriteMotor2_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor2_Queue_attributes);

  /* creation of DShot Write Motor 3 Queue */
  DShotWriteMotor3_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor3_Queue_attributes);

  /* creation of DShot Write Motor 4 Queue */
  DShotWriteMotor4_QueueHandle = osMessageQueueNew(10, sizeof(uint16_t), &DShotWriteMotor4_Queue_attributes);
  /* USER CODE END RTOS_QUEUES */

  /* Create the thread(s) */
  /* creation of Arm_Task */
  Arm_TaskHandle = osThreadNew(Start_Arm_Task, NULL, &Arm_Task_attributes);

  /* creation of BMI_Task */
  BMI_TaskHandle = osThreadNew(Start_BMI_Task, NULL, &BMI_Task_attributes);

  /* creation of SendComms */
  SendCommsHandle = osThreadNew(Start_Send_Comms, NULL, &SendComms_attributes);

  /* creation of IdleMotor1 */
  IdleMotor1Handle = osThreadNew(Start_Idle_Motor1_Task, NULL, &IdleMotor1Handle_attributes);

  /* creation of IdleMotor2 */
  IdleMotor2Handle = osThreadNew(Start_Idle_Motor2_Task, NULL, &IdleMotor2Handle_attributes);

  /* creation of IdleMotor3 */
  IdleMotor3Handle = osThreadNew(Start_Idle_Motor3_Task, NULL, &IdleMotor3Handle_attributes);

  /* creation of IdleMotor4 */
  IdleMotor4Handle = osThreadNew(Start_Idle_Motor4_Task, NULL, &IdleMotor4Handle_attributes);

  /* creation of ZeroThrottle */
  ZeroThrottle_TaskHandle = osThreadNew(Start_Zero_Throttle_Task, NULL, &ZeroThrottle_Task_attributes);

  /* creation of DShotWrite */
  DShotWrite_TaskHandle = osThreadNew(Start_DShot_Write_Task, NULL, &DShotWrite_Task_attributes);

  /* creation of DShotWriteMotor1 */
  DShotWriteMotor1_TaskHandle = osThreadNew(Start_DShot_Write_Motor1_Task, NULL, &DShotWriteMotor1_Task_attributes);

  /* creation of DShotWriteMotor2 */
  DShotWriteMotor2_TaskHandle = osThreadNew(Start_DShot_Write_Motor2_Task, NULL, &DShotWriteMotor2_Task_attributes);

  /* creation of DShotWriteMotor3 */
  DShotWriteMotor3_TaskHandle = osThreadNew(Start_DShot_Write_Motor3_Task, NULL, &DShotWriteMotor3_Task_attributes);

  /* creation of DShotWriteMotor4 */
  DShotWriteMotor4_TaskHandle = osThreadNew(Start_DShot_Write_Motor4_Task, NULL, &DShotWriteMotor4_Task_attributes);
  
  /* creation of StreamQuaternio */
  StreamQuaternioHandle = osThreadNew(Start_StreamQuaternion, NULL, &StreamQuaternio_attributes);

  /* USER CODE BEGIN RTOS_THREADS */
  /* add threads, ... */
  /* USER CODE END RTOS_THREADS */

  /* USER CODE BEGIN RTOS_EVENTS */
  /* add events, ... */
  /* USER CODE END RTOS_EVENTS */

  /* Start scheduler */
  osKernelStart();

  /* We should never get here as control is now taken by the scheduler */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {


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
  hi2c1.Init.Timing = 0x10707DBC;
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
  hi2c2.Init.Timing = 0x10707DBC;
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
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_8;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  hspi1.Init.CRCPolynomial = 0x0;
  hspi1.Init.NSSPMode = SPI_NSS_PULSE_DISABLE;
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
  hspi4.Init.DataSize = SPI_DATASIZE_4BIT;
  hspi4.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi4.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi4.Init.NSS = SPI_NSS_SOFT;
  hspi4.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_2;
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

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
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
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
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
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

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
}


  /* @brief USB_OTG_FS Initialization Function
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
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_2|GPIO_PIN_3|GPIO_PIN_10|GPIO_PIN_11, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(SPI4_CS_GPIO_Port, SPI4_CS_Pin, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPS_NRST_Pin|GPS_LNEn_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(GPIOE, GPIO_PIN_10|GPIO_PIN_11, GPIO_PIN_RESET);

  /*Configure GPIO pins : GPS_NRST_Pin GPS_LNEn_Pin */
  //GPIO_InitStruct.Pin = GPS_NRST_Pin|GPS_LNEn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOE, &GPIO_InitStruct);

  /*Configure GPIO pins : GPS_NRST_Pin GPS_LNEn_Pin */
  //GPIO_InitStruct.Pin = GPS_NRST_Pin|GPS_LNEn_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  /*Configure GPIO pin : PB2 */
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  GPIO_InitStruct.Alternate = GPIO_AF7_SPI3;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  /*Configure GPIO pin : SPI4_CS_Pin */
  GPIO_InitStruct.Pin = SPI4_CS_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(SPI4_CS_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : PD14 */
  GPIO_InitStruct.Pin = GPIO_PIN_14;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOD, &GPIO_InitStruct);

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

/* USER CODE BEGIN Header_Start_Arm_Task */
/**
  * @brief  Function implementing the Arm_Task thread.
  * @param  argument: Not used
  * @retval None
  */
/* USER CODE END Header_Start_Arm_Task */
void Start_Arm_Task(void *argument)
{
  /* USER CODE BEGIN 5 */
	dshot_init(DSHOT600);

  /* Infinite loop */
  for(;;)
  {
	 // arm the drone
	 osSemaphoreAcquire(ArmSemHandle, osWaitForever);
	 arm();
  }
  /* USER CODE END Start_Arm_Task */
}

/* USER CODE BEGIN Header_Start_BMI_Task */
/**
* @brief Function implementing the BMI_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Header_Start_BMI_Task */
void Start_BMI_Task(void *argument)
{
  /* USER CODE BEGIN Start_BMI_Task */
  /* Infinite loop */
  for(;;)
  {
	  osDelay(10);
//	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
//	osDelay(1000);
//	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
//	osDelay(1000);

	//BMI323_readAll();
	//HAL_Delay(100);
    //osDelay(100);
  }
  /* USER CODE END Start_BMI_Task */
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

  tusb_init(0, &dev_init);
  for(;;)
  {
	tud_task(); //required to be called periodically for TinyUSB
  }
  /* USER CODE END Start_Send_Comms */
}

/* USER CODE BEGIN Start_Idle_Motor1_Task */
/**
* @brief Function implementing the Idle_Motor1_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_Idle_Motor1_Task */
void Start_Idle_Motor1_Task(void *argument)
{
  /* USER CODE BEGIN Start_Idle_Motor1_Task */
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
  /* USER CODE END Start_Idle_Motor1_Task */
}

/* USER CODE BEGIN Start_Idle_Motor2_Task */
/**
* @brief Function implementing the Idle_Motor2_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_Idle_Motor2_Task */
void Start_Idle_Motor2_Task(void *argument)
{
  /* USER CODE BEGIN Start_Idle_Motor2_Task */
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
  /* USER CODE END Start_Idle_Motor2_Task */
}

/* USER CODE BEGIN Start_Idle_Motor3_Task */
/**
* @brief Function implementing the Idle_Motor3_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_Idle_Motor3_Task */
void Start_Idle_Motor3_Task(void *argument)
{
  /* USER CODE BEGIN Start_Idle_Motor3_Task */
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
  /* USER CODE END Start_Idle_Motor3_Task */
}

/* USER CODE BEGIN Start_Idle_Motor3_Task */
/**
* @brief Function implementing the Idle_Motor4_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_Idle_Motor4_Task */
void Start_Idle_Motor4_Task(void *argument)
{
  /* USER CODE BEGIN Start_Idle_Motor4_Task */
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
  /* USER CODE END Start_Idle_Motor4_Task */
}

/* USER CODE BEGIN Start_Zero_Throttle_Task */
/**
* @brief Function implementing the Zero_Throttle_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_Zero_Throttle_Task */
void Start_Zero_Throttle_Task(void *argument)
{
  /* USER CODE BEGIN Start_Zero_Throttle_Task */
  /* Infinite loop */
  for(;;)
  {
	  osSemaphoreAcquire(ZeroThrottleSemHandle, osWaitForever);
	  zero_throttle();
  }
  /* USER CODE END Start_Zero_Throttle_Task */
}

/* USER CODE BEGIN Start_DShot_Write_Task */
/**
* @brief Function implementing the DShot_Write_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_DShot_Write_Task */
void Start_DShot_Write_Task(void *argument)
{
  /* USER CODE BEGIN Start_DShot_Write_Task */
  /* Infinite loop */
  for(;;)
  {
	  // write to the motors
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWrite_QueueHandle, &throttle_value, NULL, osWaitForever);
	  uint16_t throttle[] = {throttle_value, throttle_value, throttle_value, throttle_value};
	  dshot_write(throttle);

  }
  /* USER CODE END Start_DShot_Write_Task */
}

/* USER CODE BEGIN Start_DShot_Write_Motor1_Task */
/**
* @brief Function implementing the DShot_Write_Motor1_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_DShot_Write_Motor1_Task */
void Start_DShot_Write_Motor1_Task(void *argument)
{
  /* USER CODE BEGIN Start_DShot_Write_Motor1_Task */
  /* Infinite loop */
  for(;;)
  {
	  // write to the motor 1
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWriteMotor1_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_one(throttle_value);

  }
  /* USER CODE END Start_DShot_Write_Motor1_Task */
}

/* USER CODE BEGIN Start_DShot_Write_Motor2_Task */
/**
* @brief Function implementing the DShot_Write_Motor2_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_DShot_Write_Motor2_Task */
void Start_DShot_Write_Motor2_Task(void *argument)
{
  /* USER CODE BEGIN Start_DShot_Write_Motor2_Task */
  /* Infinite loop */
  for(;;)
  {
	  // write to the motor 2
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWriteMotor2_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_two(throttle_value);

  }
  /* USER CODE END Start_DShot_Write_Motor2_Task */
}

/* USER CODE BEGIN Start_DShot_Write_Motor3_Task */
/**
* @brief Function implementing the DShot_Write_Motor3_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_DShot_Write_Motor3_Task */
void Start_DShot_Write_Motor3_Task(void *argument)
{
  /* USER CODE BEGIN Start_DShot_Write_Motor3_Task */
  /* Infinite loop */
  for(;;)
  {
	  // write to the motor 3
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWriteMotor3_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_three(throttle_value);

  }
  /* USER CODE END Start_DShot_Write_Motor3_Task */
}

/* USER CODE BEGIN Start_DShot_Write_Motor4_Task */
/**
* @brief Function implementing the DShot_Write_Motor4_Task thread.
* @param argument: Not used
* @retval None
*/
/* USER CODE END Start_DShot_Write_Motor4_Task */
void Start_DShot_Write_Motor4_Task(void *argument)
{
  /* USER CODE BEGIN Start_DShot_Write_Motor4_Task */
  /* Infinite loop */
  for(;;)
  {
	  // write to the motor 4
	  uint16_t throttle_value;
	  osMessageQueueGet(DShotWriteMotor4_QueueHandle, &throttle_value, NULL, osWaitForever);
	  dshot_write_motor_four(throttle_value);

  }
  /* USER CODE END Start_DShot_Write_Motor4_Task */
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

  int i = 1; //dummy data variable

  //create the object for the response
  cJSON *ResponseJSON;
  for(;;)
  {
	//wait on semaphore
    osSemaphoreAcquire(QuaternionSemHandle, osWaitForever);

    while(1)
    {
    	//If the streaming state is set to not stream stop the stream
    	if(USBComms_GetStreamingState() == e_NotStreaming)
    	{
    		break;
    	}

    	//Create the overall JSON object
    	ResponseJSON = cJSON_CreateObject();
		cJSON_AddStringToObject(ResponseJSON, "name", "QuaternionValues");

		//create the JSON object that will hold all the data
		cJSON* QuaternionJSON = cJSON_CreateObject();

		//Create a JSON object for all the numbers to be used
		//These JSON names can be changed..
		cJSON* QuaternionValueJSON = cJSON_CreateNumber(i);
		cJSON* QuaternionValueJSON2 = cJSON_CreateNumber(i + 1);
		cJSON* QuaternionValueJSON3 = cJSON_CreateNumber(i + 2);
		cJSON* QuaternionValueJSON4 = cJSON_CreateNumber(i + 3);


		//Add each number with a name to the JSON that holds all the data
		cJSON_AddItemToObject(QuaternionJSON, "W", QuaternionValueJSON);
		cJSON_AddItemToObject(QuaternionJSON, "X", QuaternionValueJSON2);
		cJSON_AddItemToObject(QuaternionJSON, "Y", QuaternionValueJSON3);
		cJSON_AddItemToObject(QuaternionJSON, "Z", QuaternionValueJSON4);
		cJSON_AddItemToObject(ResponseJSON, "Quaternions", QuaternionJSON);

		//Send the Quaternion values over COM port 2
		USBComms_SendQuaterions(ResponseJSON);
		i++; //increment dummy data

		osDelay(10); //delay may or may not be needed. Testing will verify
    }
  }
  /* USER CODE END Start_StreamQuaternion */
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
  * @note   This function is called  when TIM6 interrupt took place, inside
  * HAL_TIM_IRQHandler(). It makes a direct call to HAL_IncTick() to increment
  * a global variable "uwTick" used as application time base.
  * @param  htim : TIM handle
  * @retval None
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  /* USER CODE BEGIN Callback 0 */

  /* USER CODE END Callback 0 */
  if (htim->Instance == TIM6)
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
