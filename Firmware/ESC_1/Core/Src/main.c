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
#include "dma.h"
#include "tim.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdlib.h"
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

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

#define TWO_PI (2.0f * M_PI)
#define PHASE_SHIFT (TWO_PI / 3.0f)
#define SQRT3_OVER_2 0.86602540378f
#define ADC_EOC 0x01
#define MIN_DTHETA 35 //15 //5
#define MAX_DTHETA 100 //20
#define MIN_T 1
#define MAX_T 5
#define RECALCULATE_PWM_UPDATE_TIME		100
#define UPDATE_PWM_TIMER				0
#define NUMBER_OF_TIMERS			4
#define RECALCULATE_PWM_UPDATE_TIMER	1
#define THROTTLE_MAGNITUDE 0.1f


/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint16_t DShotRxBuf[DSHOT_RX_LEN] = {0u};
uint8_t DSohotFrameReady = e_FALSE;

unsigned short flags = 0;
float cos_table[360];
float sin_table[360];
unsigned short sTimer[NUMBER_OF_TIMERS];
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */
static uint16_t DSHOT_CRC_calc(uint16_t value);


static void ComputeSVPWMDuties(int theta, float magnitude, uint16_t *pdutyA, uint16_t *pdutyB, uint16_t *pdutyC);
static void SetDutyCycles(uint16_t dutyA, uint16_t dutyB, uint16_t dutyC);
static void Recalculate_Update_Time(float mv_input, uint16_t *update_time, int *dtheta);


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
  MX_TIM1_Init();
  MX_TIM2_Init();
  /* USER CODE BEGIN 2 */
  HAL_TIM_IC_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *) DShotRxBuf, DSHOT_RX_LEN);
  HAL_TIM_Base_Start_IT(&htim2);
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  HAL_Delay(1000);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
//  HAL_Delay(10);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
//  HAL_Delay(10);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
//  HAL_Delay(10);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
//  HAL_Delay(10);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
//  HAL_Delay(10);

//  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
//  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
//
//  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
//  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
//
//  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
//  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);
//
//  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, 2000);
//  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, 2000);
//  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, 2000);
//  htim1.Instance->BDTR |= TIM_BDTR_MOE;

  htim1.Instance->BDTR |= TIM_BDTR_MOE;

    uint32_t adcResult;
    char buff[10];
    float mv = 0.0f;

    for(int i=0;i<360;i++){
      cos_table[i] = cosf((float)i * M_PI / 180.0f);
      sin_table[i] = sinf((float)i * M_PI / 180.0f);
    }

    const uint32_t channels[3] = {TIM_CHANNEL_1, TIM_CHANNEL_2, TIM_CHANNEL_3};
    for (int i = 0; i < 3; ++i)
    {
      uint32_t ch = channels[i];
      HAL_TIM_PWM_Start(&htim1, ch);
      HAL_TIMEx_PWMN_Start(&htim1, ch);
    }

    int dtheta = MIN_DTHETA;
    int theta = 0.0f;
    uint16_t dutyA, dutyB, dutyC;
    uint16_t update_time = 1; //1000;

    ComputeSVPWMDuties(0, 0.11f, &dutyA, &dutyB, &dutyC);
    SetDutyCycles(dutyA, dutyB, dutyC);
    HAL_Delay(1000);  // let rotor settle to theta=0

    theta = 0;
    int target_dtheta = MIN_DTHETA;
    float startup_magnitude = 0.1f;  // higher during startup
    for (int current_dtheta = 1; current_dtheta <= target_dtheta; current_dtheta++)
    {
        // Dwell at each dtheta long enough for the rotor to accelerate to match
        for (int step = 0; step < 40; step++)
        {
            theta = (theta + current_dtheta) % 360;
            ComputeSVPWMDuties(theta, startup_magnitude, &dutyA, &dutyB, &dutyC);
            SetDutyCycles(dutyA, dutyB, dutyC);
            HAL_Delay(1);
        }
    }


  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
//	  if (sTimer[RECALCULATE_PWM_UPDATE_TIMER] == 0)
//	     {
//	       Recalculate_Update_Time(mv, &update_time, &dtheta);
//	       sTimer[RECALCULATE_PWM_UPDATE_TIMER] = RECALCULATE_PWM_UPDATE_TIME;
//	     }

	     if (sTimer[UPDATE_PWM_TIMER] == 0)
	     {
	       HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
	       theta += dtheta;
	       theta %= 360;
	       ComputeSVPWMDuties(theta, THROTTLE_MAGNITUDE, &dutyA, &dutyB, &dutyC);
	       SetDutyCycles(dutyA, dutyB, dutyC);
	       sTimer[UPDATE_PWM_TIMER] = update_time;
	     }


//
//	     if (flags & ADC_EOC)
//	     {
//	       adcResult = HAL_ADC_GetValue(&hadc1);
//	       mv = ((float)adcResult) * 3300.0f / 4095.0f;
//
//	       if (sTimer[UPDATE_LCD_TIMER] == 0) {
//	     	  sprintf(buff, "%7.2f", mv);
//	     	  LcdGoto(1, 0);
//	     	  LcdPutS(buff);
//	     	  sTimer[UPDATE_LCD_TIMER] = UPDATE_LCD_TIME;
//	       }
//
//	       flags &= ~ADC_EOC;
//	       HAL_ADC_Start_IT(&hadc1);
//	     }

//	  if(DSohotFrameReady)
//	  {
//
//		  Throttle = 0u;
//		  RxChecksum = 0u;
//		  j = 0;
//
//		  //run through the RX buffer from DMA
//		  for(i = 1; i < DSHOT_RX_LEN; i+= 2)
//		  {
//
//			  //grab the time difference between rising and falling edges
//			  TimeDifference = DShotRxBuf[i] - DShotRxBuf[i-1];
//
//			  //check how long the rising edge was
//			  if(TimeDifference < DSHOT_THRESHOLD_TICKS)
//			  {
//				  //set bit to 0
//				  DecodedDShotBuf[j] = 0u;
//				  j++;
//			  }
//			  else
//			  {
//				  //set bit to 1
//				  DecodedDShotBuf[j] = 1u;
//				  j++;
//			  }
//		  }
//
//		  //iterate through the throttle bits
//		  for(i = 0; i < THROTTLE_POS_LEN ; i++)
//		  {
//			  Throttle = ((Throttle << 1) | DecodedDShotBuf[i]); //converts to decimal
//		  }
//
//		  //get Telemetry bit
//		  Telemetry = DecodedDShotBuf[TELEMETRY_POS_LEN];
//
//		  //iterate through the checksum bits
//		  for(i = CRC_START_POS; i < CRC_POS_LEN ; i++)
//		  {
//			  RxChecksum = ((RxChecksum << 1) | DecodedDShotBuf[i]); //converts to decimal
//		  }
//
//		  //Gather bits 0 - 11 (throttle and telemetry) to use in calculating CRC
//		  ValueToCalcCRC = (Throttle << 1) | Telemetry;
//
//		  //Formula from Beta Flight description of DSHOT
//		  CalculatedChecksum = DSHOT_CRC_calc(ValueToCalcCRC);
//				  //(ValueToCalcCRC ^ (ValueToCalcCRC >> 4) ^ (ValueToCalcCRC >> 8)) & 0x0F;
//
//		  if(CalculatedChecksum != RxChecksum)
//		  {
//			  break; //bad transmission
//		  }
//		  else
//		  {
//			  if(Throttle <= 47)
//			  {
//
//			  }
//		  }
//
	  }

  //}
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
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSI;
  RCC_OscInitStruct.PLL.PLLM = RCC_PLLM_DIV1;
  RCC_OscInitStruct.PLL.PLLN = 8;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = RCC_PLLQ_DIV4;
  RCC_OscInitStruct.PLL.PLLR = RCC_PLLR_DIV2;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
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


static void ComputeSVPWMDuties(int theta, float magnitude, uint16_t *pdutyA, uint16_t *pdutyB, uint16_t *pdutyC)
{
  // Inverse Park to generate alpha and beta components from angle with vd=m, vq=0
  float v_alpha = magnitude * cos_table[theta];
  float v_beta = magnitude * sin_table[theta];

  // Inverse Clarke to get raw phases
  float va = v_alpha;
  float vb = -0.5f * v_alpha + SQRT3_OVER_2 * v_beta;
  float vc = -0.5f * v_alpha - SQRT3_OVER_2 * v_beta;

  // shift all three so that the min goes to -1 and max to 1
  float vmax = fmaxf(fmaxf(va, vb), vc);
  float vmin = fminf(fminf(va, vb), vc);
  float v0 = 0.5f * (vmax + vmin);
  va -= v0;
  vb -= v0;
  vc -= v0;

  // Scale [–1, +1] to duty [0, 100]
  // duty = (voltage_fraction + 1)/2 * 100
  *pdutyA = (uint16_t)((va + 1.0f) * 50.0f);
  *pdutyB = (uint16_t)((vb + 1.0f) * 50.0f);
  *pdutyC = (uint16_t)((vc + 1.0f) * 50.0f);
}

static void SetDutyCycles(uint16_t dutyA_pct, uint16_t dutyB_pct, uint16_t dutyC_pct)
{
  // Read the auto-reload (ARR) so we know full-scale
  uint32_t arr = __HAL_TIM_GET_AUTORELOAD(&htim1);

  // Compute compare values
  uint16_t cmpA = (uint16_t)((arr * dutyA_pct) / 100.0f);
  uint16_t cmpB = (uint16_t)((arr * dutyB_pct) / 100.0f);
  uint16_t cmpC = (uint16_t)((arr * dutyC_pct) / 100.0f);

  // Write them into TIM1 channels 1–3
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, cmpA);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, cmpB);
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3, cmpC);
}

static void Recalculate_Update_Time(float mv_input,
                                    uint16_t *update_time,
                                    int *dtheta)
{
  // mv_input clamped from 0 to 3300
  if (mv_input < 0.0f)
  {
    mv_input = 0.0f;
  }
  else if (mv_input > 3300.0f)
    mv_input = 3300.0f;

  // normalize to [0, 1]
  float ratio = mv_input / 3300.0f;

  // time is proportionaly to negative mv_input
  *update_time = MAX_T - (uint16_t)(ratio * (MAX_T - MIN_T));
  // dtheta is proportional to mv_input
  *dtheta = MIN_DTHETA + (int)(ratio * (MAX_DTHETA - MIN_DTHETA));
}

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
	if(htim->Instance != TIM2) return;
	unsigned short sIndex;
	//__disable_irq();

	for (sIndex=0; sIndex < NUMBER_OF_TIMERS; sIndex++)
	{
		if (sTimer[sIndex] != 0)
		{
			sTimer[sIndex]--;
		}

	}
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
