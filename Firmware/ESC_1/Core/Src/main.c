/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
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

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdlib.h"
#include <stdbool.h>
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DSHOT_RX_LEN 32 //captures both edges 2 x 16 bits = 32

//Duty cycle of bit 1 = 74.85%; seconds per bit is 1.67us
#define DSHOT_600_BIT_TIME 1.67 * .7485 //in microseconds; from DSHOT github page
#define THROTTLE_POS_LEN 11 //bits 0-11 are throttle
#define TELEMETRY_POS_LEN 11 //bit 12 is TELEMETRY
#define CRC_START_POS 12 //13th bit is the start of CRC
#define CRC_POS_LEN 16 //bits 13-16 are the checksum
#define DSHOT_THRESHOLD_TICKS 20
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
TIM_HandleTypeDef htim3;
DMA_HandleTypeDef hdma_tim3_ch1;

/* USER CODE BEGIN PV */
volatile uint16_t DShotRxBuf[DSHOT_RX_LEN] = {0u};
uint8_t DSohotFrameReady = e_FALSE;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_TIM3_Init(void);
/* USER CODE BEGIN PFP */
static uint16_t DSHOT_CRC_calc(uint16_t value);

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

	//looping variables
	int i = 0u;
	int j = 0u;

	//variables to hold recieved information
	uint16_t DecodedDShotBuf[16] = {0u};
	uint32_t Throttle = 0u;
	uint8_t Telemetry = 0u;
	uint16_t RxChecksum = 0u;

	//variables used in calculations on received info
	uint32_t ValueToCalcCRC = 0u;
	uint16_t CalculatedChecksum = 0u;
	float TimeDifference = 0.0f;

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM3_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_IC_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *) DShotRxBuf, DSHOT_RX_LEN);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */
	  if(DSohotFrameReady)
	  {

		  Throttle = 0u;
		  RxChecksum = 0u;
		  j = 0;

		  //run through the RX buffer from DMA
		  for(i = 1; i < DSHOT_RX_LEN; i+= 2)
		  {

			  //grab the time difference between rising and falling edges
			  TimeDifference = DShotRxBuf[i] - DShotRxBuf[i-1];

			  //check how long the rising edge was
			  if(TimeDifference < DSHOT_THRESHOLD_TICKS)
			  {
				  //set bit to 0
				  DecodedDShotBuf[j] = 0u;
				  j++;
			  }
			  else
			  {
				  //set bit to 1
				  DecodedDShotBuf[j] = 1u;
				  j++;
			  }
		  }

		  //iterate through the throttle bits
		  for(i = 0; i < THROTTLE_POS_LEN ; i++)
		  {
			  Throttle = ((Throttle << 1) | DecodedDShotBuf[i]); //converts to decimal
		  }

		  //get Telemetry bit
		  Telemetry = DecodedDShotBuf[TELEMETRY_POS_LEN];

		  //iterate through the checksum bits
		  for(i = CRC_START_POS; i < CRC_POS_LEN ; i++)
		  {
			  RxChecksum = ((RxChecksum << 1) | DecodedDShotBuf[i]); //converts to decimal
		  }

		  //Gather bits 0 - 11 (throttle and telemetry) to use in calculating CRC
		  ValueToCalcCRC = (Throttle << 1) | Telemetry;

		  //Formula from Beta Flight description of DSHOT
		  CalculatedChecksum = DSHOT_CRC_calc(ValueToCalcCRC);
				  //(ValueToCalcCRC ^ (ValueToCalcCRC >> 4) ^ (ValueToCalcCRC >> 8)) & 0x0F;

		  if(CalculatedChecksum != RxChecksum)
		  {
			  break; //bad transmission
		  }
		  else
		  {
			  if(Throttle <= 47)
			  {

			  }
		  }

	  }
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

  /** Configure the main internal regulator output voltage
  */
  HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSI;
  RCC_OscInitStruct.HSIState = RCC_HSI_ON;
  RCC_OscInitStruct.HSIDiv = RCC_HSI_DIV1;
  RCC_OscInitStruct.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_NONE;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_HSI;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_0) != HAL_OK)
  {
    Error_Handler();
  }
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

  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_IC_InitTypeDef sConfigIC = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_IC_Init(&htim3) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigIC.ICPolarity = TIM_INPUTCHANNELPOLARITY_BOTHEDGE;
  sConfigIC.ICSelection = TIM_ICSELECTION_DIRECTTI;
  sConfigIC.ICPrescaler = TIM_ICPSC_DIV1;
  sConfigIC.ICFilter = 0;
  if (HAL_TIM_IC_ConfigChannel(&htim3, &sConfigIC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Channel1_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Channel1_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Channel1_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

////////////////////////////////////////
//
// weakly defined in stm32g0xx_hal_tim.c
//
// callback function to allow beginning
// of DSHOT processing
//
////////////////////////////////////////
void HAL_TIM_IC_CaptureCallback(TIM_HandleTypeDef *htim)
{
	if(htim->Instance == TIM3)
	{
		DSohotFrameReady = e_TRUE;
	}
}

//////////////////////////////////////////////////////////////
/// Function: DSHOT_CRC_calc
///
/// Description: Function to calculate the CRC of the received
/// DSHOT signal. Comes from DSHOT.c from github
///
///
/// Inputs: value of the DSHOT signal in binary
///
///
/// Outputs: crc value
///
///
///////////////////////////////////////////////////////////////
static uint16_t DSHOT_CRC_calc(uint16_t value)
{

	// compute checksum
	unsigned csum = value;
	unsigned csum_data = value;

	for (int i = 0; i < 2; i++)
	{
		csum_data >>= 4;
		csum ^=  csum_data; // xor data by nibbles
	}


	return csum & 0xf;
}

/* USER CODE END 4 */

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
