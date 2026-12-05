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
#include "adc.h"
#include "comp.h"
#include "dma.h"
#include "tim.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "stdlib.h"
#include <stdbool.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include "Motors.h"
#include "BLDC_Comm.h"
#include "esc_id.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define DSHOT_RX_LEN 32 //captures both edges 2 x 16 bits = 32

#define THROTTLE_POS_LEN 11 //bits 0-11 are throttle
#define TELEMETRY_POS_LEN 11 //bit 12 is TELEMETRY
#define CRC_START_POS 12 //13th bit is the start of CRC
#define CRC_POS_LEN 16 //bits 13-16 are the checksum


#define DSHOT_KBAUD            600UL
#define DSHOT_BIT_TICKS        (SYSCLK_HZ / (DSHOT_KBAUD * 1000UL))     // 213 @300, 106 @600
#define DSHOT_THRESHOLD_TICKS  ((DSHOT_BIT_TICKS * 9UL) / 16UL)         // between 0.375 and 0.75 bit
#define DSHOT_MIN_HIGH_TICKS   (DSHOT_BIT_TICKS / 4UL)
#define DSHOT_MAX_HIGH_TICKS   ((DSHOT_BIT_TICKS * 7UL) / 8UL)


/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */
volatile uint16_t DShotRxBuf[DSHOT_RX_LEN] = {0u};
uint8_t DSohotFrameReady = e_FALSE;
uint8_t level = 0u;
uint16_t comp_en = 0u;

unsigned short flags = 0;

volatile uint16_t ol_fail_steps = 0u;   //commutations at min period, no handoff
volatile uint32_t ol_start_ms   = 0u;   // when this open-loop attempt began
volatile uint32_t ol_retry_ms   = 0u;   // when the last attempt gave up
//static uint8_t  ol_attempts   = 0u;   // consecutive failed attempts

volatile uint32_t g_reset_cause = 0u;

volatile uint32_t g_dbg_main_loops = 0u;

volatile uint32_t g_dbg_isr_load_pct = 0u;
volatile uint32_t g_dbg_isr_load_max = 0u;
volatile uint32_t g_dbg_gu_load      = 0u;   // load at the last closed-loop give-up */

volatile uint32_t ol_step_period = OPEN_LOOP_START_US;
volatile uint8_t  settle_count   = 0u;
volatile uint8_t  ol_good_zc     = 0u;
volatile uint8_t  ol_attempts    = 0u;

volatile uint32_t g_dbg_gu_period, g_dbg_gu_duty, g_dbg_gu_step;

//FIXME TELEM DEBUG VARs
extern volatile uint8_t g_telem_request;
volatile uint32_t g_tx_calls = 0, g_tx_ok = 0;
volatile int      g_tx_last  = -1;



/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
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
	g_reset_cause = RCC->CSR;
	RCC->CSR |= RCC_CSR_RMVF;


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
  MX_COMP2_Init();
  MX_TIM14_Init();
  MX_TIM16_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  HAL_HalfDuplex_EnableTransmitter(&huart1);
  Sense_Init();
  EscId_Init();

  Motors_comparator2_init();
  HAL_TIM_IC_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *) DShotRxBuf, DSHOT_RX_LEN);
  HAL_TIM_Base_Start_IT(&htim2);

  TIM14->SR = 0U;
  NVIC_ClearPendingIRQ(TIM14_IRQn);
  TIM14->DIER |= TIM_DIER_UIE;


   NVIC_SetPriority(TIM14_IRQn, 0);
   NVIC_SetPriority(ADC1_COMP_IRQn, 1);
   NVIC_SetPriority(DMA1_Channel1_IRQn, 2);
   NVIC_SetPriority(TIM16_IRQn, 1);

 // NVIC_SetPriority(TIM14_IRQn, 0);
  NVIC_EnableIRQ(TIM14_IRQn);



  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  HAL_Delay(1000);
  //HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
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
  HAL_TIM_Base_Start(&htim16);
  TIM16->SR = 0U;
    NVIC_ClearPendingIRQ(TIM16_IRQn);
    TIM16->DIER |= TIM_DIER_UIE;
    NVIC_EnableIRQ(TIM16_IRQn);

  //NVIC_SetPriority(TIM16_IRQn, 1);   // below TIM14, above main loop

  //test throttle
  //g_throttle = 300u;
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
//  HAL_Delay(100);
//  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);


  //start all the PWM channels
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);


  HAL_Delay(1000);

  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
//	  HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
//	  HAL_Delay(500);

	  Main_ESCUpdate();
	  static uint32_t last_led = 0;
	  if ((millis() - last_led) >= 500U)
	  {
		//HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
		last_led = millis();
	  }

	  Sense_Update();
	  Telem_Service();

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


void Main_ESCUpdate(void)
{
	static uint32_t align_start_ms  = 0u;
	static uint32_t ol_last_comm_us = 0u;

	//open-loop BEMF validation state
	static uint8_t  ol_bemf_count = 0u;   // consecutive confirming polls this step
	static uint8_t  ol_zc_seen    = 0u;   // a crossing was confirmed this step



	uint32_t now_us = micros();
	uint32_t now_ms = millis();

	g_dbg_main_loops++;

	{
		static uint32_t load_t0 = 0u, load_busy0 = 0u;
		const uint32_t dt = now_us - load_t0;
		if (dt >= 100000u)
		{
			const uint32_t busy_now = g_dbg_isr_us_comp + g_dbg_isr_us_tim14;
			const uint32_t busy     = busy_now - load_busy0;
			g_dbg_isr_load_pct = busy / (dt / 100u);
			if ((g_esc_state == e_MotorCLOSEDLOOP) && (g_dbg_isr_load_pct > g_dbg_isr_load_max))
			{
				g_dbg_isr_load_max = g_dbg_isr_load_pct;
			}
			load_t0    = now_us;
			load_busy0 = busy_now;
		}
	}


//	static uint32_t duty_ramp_ms = 0u;
//	uint16_t duty_target = Motors_throttle_to_duty(g_throttle);
//
//	if (g_esc_state != e_MotorCLOSEDLOOP)
//	{
//	    g_pwm_duty = duty_target;
//	}
//	else if ((now_ms - duty_ramp_ms) >= 1u)
//	{
//	    duty_ramp_ms = now_ms;
//	    if ((g_pwm_duty + DUTY_RAMP_STEP) < duty_target)
//	    {
//	    	g_pwm_duty += DUTY_RAMP_STEP;
//	    }
//	    else
//	    {
//	    	g_pwm_duty  = duty_target;
//	    }
//	}

	static uint32_t duty_ramp_ms = 0u;
	const uint16_t thr = g_throttle;        // one snapshot per pass
	uint16_t target = Motors_throttle_to_duty(thr);

	if (g_esc_state != e_MotorCLOSEDLOOP)
	{
		g_pwm_duty = target;
	}
	else
	{
		uint32_t dt = now_ms - duty_ramp_ms;
		if (dt > 0u)
		{
			duty_ramp_ms = now_ms;
			if (dt > 5u) { dt = 5u; }

			if ((zc_count < HANDOFF_HOLD_ZC) && (target < OPEN_LOOP_DUTY))
			{
				target = OPEN_LOOP_DUTY;
			}

			const uint32_t per = g_period_filt;
			if (per >= ZC_MIN_PERIOD_US)
			{
				const uint32_t d_bemf  = DUTY_BEMF_K / per;
				// proportional margin absorbs KV error and load current that grows with speed;
				// the fixed headroom is what still limits a punch from low RPM
				const uint32_t hi = d_bemf + (d_bemf >> 2) + DUTY_HEADROOM;
				const uint32_t lo = (d_bemf > DUTY_HEADROOM) ? (d_bemf - DUTY_HEADROOM) : 0u;
				if (target > hi) { target = (uint16_t)hi; }
				if (target < lo) { target = (uint16_t)lo; }
			}

			uint32_t slew = (per > 0u) ? (DUTY_SLEW_K / per) : 1u;
			if (slew < 1u)            { slew = 1u; }
			if (slew > DUTY_SLEW_MAX) { slew = DUTY_SLEW_MAX; }
			slew *= dt;

			const int32_t d   = g_pwm_duty;
			const int32_t gap = (int32_t)target - d;
			int32_t step = (gap * (int32_t)dt) / (1 << DUTY_FILT_SHIFT);
			if ((step == 0) && (gap != 0)) { step = (gap > 0) ? 1 : -1; }
			if (step >  (int32_t)slew)     { step =  (int32_t)slew; }
			if (step < -(int32_t)slew)     { step = -(int32_t)slew; }
			g_pwm_duty = (uint16_t)(d + step);
		}
	}

	switch (g_esc_state)
	{
		case (e_MotorIDLE):
		{
			Motors_coast();

			Motors_bemf_reset();
			ol_bemf_count = 0u;
			ol_zc_seen    = 0u;
			ol_good_zc    = 0u;
			settle_count  = 0u;
			ol_fail_steps = 0u;

			if (thr < 48u)
			{
				// throttle back at idle
				ol_attempts = 0u;
			}
			else if (((now_ms - ol_retry_ms) >= OL_RETRY_COOLDOWN_MS)
			      && (ol_attempts < OL_MAX_ATTEMPTS))
			{
				g_step = 0u;
				align_start_ms = now_ms;
				g_esc_state = e_MotorALIGN;

				Motors_commutation_step(0u, ALIGN_DUTY);
				g_last_comm_us = now_us;
			}
			break;
		}

		case (e_MotorALIGN):
		{
			if (thr < 48u)
			{
				g_esc_state = e_MotorIDLE;
				break;
			}

			if ((now_ms - align_start_ms) >= ALIGN_HOLD_MS)
			{
				ol_step_period  = OPEN_LOOP_START_US;
				ol_last_comm_us = now_us;
				ol_start_ms     = now_ms;
				ol_fail_steps   = 0u;
				g_esc_state     = e_MotorOPENLOOP;
			}
			break;
		}

		case (e_MotorOPENLOOP):
		{
			if (thr < 48u)
			{
				g_esc_state = e_MotorIDLE;
				break;
			}


			uint16_t ol_duty = OPEN_LOOP_DUTY;
			uint32_t elapsed = now_us - ol_last_comm_us;

			if (elapsed >= ol_step_period)
			{
				/* score the step that just finished */
				if (ol_step_period <= OPEN_LOOP_VALIDATE_US)
				{
					if (ol_zc_seen)
					{
						if (ol_good_zc < 255u)
						{
							ol_good_zc++;
						}
						if (ol_good_zc > g_dbg_best_zc)
						{
							g_dbg_best_zc = ol_good_zc;
						}
					}
					else
					{
						ol_good_zc = 0u;   /* any miss restarts the run */
					}
				}
				ol_zc_seen    = 0u;
				ol_bemf_count = 0u;

				g_step = (g_step + 1u) % 6u;
				Motors_commutation_step(g_step, ol_duty);
				Motors_comparator2_set_phase(g_step);   /* stays disarmed, we poll */

				ol_last_comm_us = now_us;
				g_last_comm_us  = now_us;

				if (ol_step_period <= OPEN_LOOP_MIN_US)
				{
					if (settle_count  < 255u)
					{
						settle_count++;
					}
					if (ol_fail_steps < 65535u)
					{
						ol_fail_steps++;
					}
				}

				if (ol_step_period > OPEN_LOOP_MIN_US + OPEN_LOOP_RAMP_US)
				{
					ol_step_period -= OPEN_LOOP_RAMP_US;
				}
				else
				{
					ol_step_period = OPEN_LOOP_MIN_US;
				}
			}
			else
			{
				if ((ol_step_period <= OPEN_LOOP_VALIDATE_US)
				 && (elapsed > (ol_step_period / 4u)))
				{
					uint8_t lvl = Motors_comp_sample();

					if (lvl == Motors_comp_expected(g_step))
					{
						if (ol_bemf_count < 255u)
						{
							ol_bemf_count++;
						}
						if (ol_bemf_count >= OL_BEMF_CONFIRM)
						{
							ol_zc_seen = 1u;
						}
					}
					else if (lvl != 2u)
					{

						if (ol_bemf_count > 0u)
						{
							ol_bemf_count--;
						}
					}
				}
			}

			//handoff, gated on confirmed crossings
			if ((ol_step_period <= OPEN_LOOP_MIN_US)
			 && (settle_count >= OL_SETTLE_STEPS)
			 && (ol_good_zc   >= OL_GOOD_ZC_REQUIRED))
			{
				settle_count  = 0u;
				ol_good_zc    = 0u;
				ol_bemf_count = 0u;
				ol_zc_seen    = 0u;
				ol_fail_steps = 0u;

				g_period_filt   = ol_step_period;
				g_period_prev   = ol_step_period;
				g_comm_delay_us = (ol_step_period * (30u - ZC_ADVANCE_DEG)) / 60u;
				g_last_zc_us    = now_us;
				g_filter_level  = FILTER_LEVEL_START;
				zc_count        = 0u;
				g_pwm_duty = OPEN_LOOP_DUTY;

				Motors_comparator2_set_phase(g_step);


				g_tim14_purpose = e_TIM14_BLANK_DONE;
				Motors_tim14_start(Motors_blank_us());

				g_dbg_handoffs++;
				g_esc_state = e_MotorCLOSEDLOOP;
			}
			//give up ramp bottomed out with no handoff, or attempt ran too long
			else if (((ol_step_period <= OPEN_LOOP_MIN_US) && (ol_fail_steps >= OL_GIVEUP_STEPS))
			      || ((now_ms - ol_start_ms) >= OL_GIVEUP_MS))
			{
				Motors_coast();

				Motors_bemf_reset();
				ol_bemf_count  = 0u;
				ol_zc_seen     = 0u;
				ol_good_zc     = 0u;
				ol_fail_steps  = 0u;
				settle_count   = 0u;
				ol_step_period = OPEN_LOOP_START_US;

				if (ol_attempts < 255u) { ol_attempts++; }
				ol_retry_ms = now_ms;
				g_dbg_giveups++;
				g_esc_state = e_MotorIDLE;
			}

			break;
		}

		case (e_MotorCLOSEDLOOP):
		{
			//reset failures once inside closed loop
			if (zc_count > 100u)
			{
				ol_attempts = 0u;
			}

			if (thr < 48u)
			{
				Motors_coast();
				g_esc_state    = e_MotorIDLE;
				ol_step_period = OPEN_LOOP_START_US;
				settle_count   = 0u;
				ol_fail_steps  = 0u;
				break;
			}

			if (g_miss_run >= ZC_MAX_MISSES)
			{
				g_dbg_gu_period = g_period_filt;
				g_dbg_gu_duty   = g_pwm_duty;
				g_dbg_gu_step   = g_step;
				g_dbg_gu_load   = g_dbg_isr_load_pct;
			    g_dbg_giveups++;
			    if (ol_attempts < 255u) { ol_attempts++; }
			    ol_retry_ms    = now_ms;
			    ol_step_period = OPEN_LOOP_START_US;
			    settle_count   = 0u;
			    ol_fail_steps  = 0u;
			    g_esc_state    = e_MotorIDLE;
			    break;
			}

			// stall detection no ZC for too long
			int32_t  zc_delta      = (int32_t)(micros() - g_last_zc_us);
			uint32_t time_since_zc = (zc_delta > 0) ? (uint32_t)zc_delta : 0u;

			uint32_t stall_limit   = g_comm_delay_us * STALL_TIMEOUT_MULT;
			if (stall_limit < STALL_MIN_US) { stall_limit = STALL_MIN_US; }

			if ((stall_limit > 0u) && (time_since_zc > stall_limit))
			{
				g_dbg_stalls++;
				g_stall_step = g_step;

				if (ol_attempts < 255u) { ol_attempts++; }
				ol_fail_steps = 0u;

				if (ol_attempts >= OL_MAX_ATTEMPTS)
				{
					Motors_coast();
					Motors_bemf_reset();
					ol_bemf_count  = 0u;
					ol_zc_seen     = 0u;
					ol_good_zc     = 0u;
					settle_count   = 0u;
					ol_step_period = OPEN_LOOP_START_US;
					ol_retry_ms    = now_ms;
					g_esc_state    = e_MotorIDLE;
					break;
				}

				// otherwise re-align and try again
				Motors_coast();

				g_step         = 0u;
				align_start_ms = now_ms;
				ol_step_period = OPEN_LOOP_START_US;
				settle_count   = 0u;

				Motors_bemf_reset();
				ol_bemf_count = 0u;
				ol_zc_seen    = 0u;
				ol_good_zc    = 0u;

				g_esc_state = e_MotorALIGN;
				Motors_commutation_step(0u, ALIGN_DUTY);
				g_last_comm_us = now_us;
			}


			break;
		}
	}
}

void Main_ProcessDshotFrame()
{

	HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);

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
				  //bad transmission
			  }
			  else
			  {
				  if(Throttle <= 47)
				  {
					 g_throttle = 0;
				  }
				  else
				  {
					  g_throttle = Throttle;
					  //g_test_throttle = Throttle; //setting this throttle does not move the motors!!
				  }
//				  if (Telemetry)
//				  {
//					  g_telem_request = 1u;
//				  }
			  }

		  }
}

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
		Main_ProcessDshotFrame();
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
uint16_t DSHOT_CRC_calc(uint16_t value)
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

uint32_t micros(void)
{
	uint32_t prim = __get_PRIMASK();
	__disable_irq();

	uint32_t of  = g_tim16_overflow;
	uint16_t cnt = TIM16->CNT;

	if (TIM16->SR & TIM_SR_UIF) { cnt = TIM16->CNT; of++; }

	__set_PRIMASK(prim);
	return (of << 16) | cnt;
}


uint32_t millis(void)
{
	return g_ms;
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
