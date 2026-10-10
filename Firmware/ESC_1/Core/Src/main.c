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
#include "comp.h"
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
#include "Motors.h"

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

/* PATCH: DSHOT bit decoding.
 *
 * The old threshold was 20 TIM3 ticks = 0.31 us at 64 MHz. Every real DSHOT
 * high time is longer (DSHOT300: 1.25 / 2.5 us = 80 / 160 ticks, DSHOT600:
 * 40 / 80), so every bit decoded as 1. 0xFFFF is throttle 2047, telemetry 1,
 * CRC 0xF, and 0xF is the CORRECT CRC for that frame, so it passed: plugging
 * in a flight controller would have commanded MAX_DUTY.
 *
 * Now the threshold comes from the bit rate, and any high time outside a
 * plausible window rejects the whole frame (wrong rate, misaligned buffer,
 * noise). DSHOT_KBAUD must match the FC. If it is wrong in the 300 direction
 * (set 300, FC sends 600) every pulse is too short and frames are dropped,
 * which fails safe. */
#define DSHOT_KBAUD            300UL
#define DSHOT_BIT_TICKS        (SYSCLK_HZ / (DSHOT_KBAUD * 1000UL))     /* 213 @300, 106 @600 */
#define DSHOT_THRESHOLD_TICKS  ((DSHOT_BIT_TICKS * 9UL) / 16UL)         /* between 0.375 and 0.75 bit */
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

/* PATCH: these three were shadowed by same-named statics inside
 * Main_ESCUpdate(), so a debugger watch on them showed these unused copies
 * (always 0). The locals are gone; Main_ESCUpdate() uses these now. */
volatile uint16_t ol_fail_steps = 0u;   /* commutations at min period, no handoff */
volatile uint32_t ol_start_ms   = 0u;   /* when this open-loop attempt began */
volatile uint32_t ol_retry_ms   = 0u;   /* when the last attempt gave up */
//static uint8_t  ol_attempts   = 0u;   /* consecutive failed attempts */

/* PATCH: global so it is visible in the debugger after the fact */
volatile uint32_t g_reset_cause = 0u;

/* PATCH 3: main-loop pass counter. Compare its rate at 1000 vs 1100: if it
 * collapses, the interrupts are eating the CPU. */
volatile uint32_t g_dbg_main_loops = 0u;

/* PATCH 5: interrupt CPU load, computed in the main loop every ~100 ms */
volatile uint32_t g_dbg_isr_load_pct = 0u;
volatile uint32_t g_dbg_isr_load_max = 0u;
volatile uint32_t g_dbg_gu_load      = 0u;   /* load at the last closed-loop give-up */

volatile uint32_t ol_step_period = OPEN_LOOP_START_US;
volatile uint8_t  settle_count   = 0u;
volatile uint8_t  ol_good_zc     = 0u;
volatile uint8_t  ol_attempts    = 0u;

volatile uint32_t g_dbg_gu_period, g_dbg_gu_duty, g_dbg_gu_step;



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
	/* PATCH: clear the flags. Without RMVF, PWRRSTF from the first power-up
	 * stays set forever and every later reset looks like a power reset. */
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
  /* USER CODE BEGIN 2 */
  Motors_comparator2_init();
  HAL_TIM_IC_Start_DMA(&htim3, TIM_CHANNEL_1, (uint32_t *) DShotRxBuf, DSHOT_RX_LEN);
  HAL_TIM_Base_Start_IT(&htim2);

  TIM14->SR = 0U;
  NVIC_ClearPendingIRQ(TIM14_IRQn);
  TIM14->DIER |= TIM_DIER_UIE;

  /* ===== FIX 3 prerequisite: TIM14 must be able to preempt the comparator ===== */
   NVIC_SetPriority(TIM14_IRQn, 0);
   NVIC_SetPriority(ADC1_COMP_IRQn, 1);   /* comp.c MspInit set this to 0 */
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
  g_throttle = 900u;
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
  HAL_Delay(100);
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);


  //start all the PWM channels
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
  HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_3);

  if (g_reset_cause & RCC_CSR_PWRRSTF)
  {
      // power-on / brownout / power-down reset
      for (int i = 0; i < 5; i++) {
          //HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
          HAL_Delay(1000);
      }
  }
  else if (g_reset_cause & RCC_CSR_PINRSTF)
  {
      // NRST pin reset
      for (int i = 0; i < 2; i++) {
          //HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
          HAL_Delay(1000);
      }
  }
  else if (g_reset_cause & RCC_CSR_IWDGRSTF)
  {
      // watchdog reset
      for (int i = 0; i < 8; i++) {
          //HAL_GPIO_TogglePin(GPIOA, GPIO_PIN_0);
          HAL_Delay(1000);
      }
  }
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


//void Main_ESCUpdate()
//{
//	static uint32_t align_start_ms = 0u;
//	static uint32_t ol_last_comm_us = 0u;
//	static uint32_t ol_step_period = OPEN_LOOP_START_US;
//	static uint8_t  settle_count     = 0u;
//
//	/* ===== FIX 5: open-loop BEMF validation state ===== */
//		static uint8_t  ol_bemf_count = 0u;   /* consecutive confirming polls this step */
//		static uint8_t  ol_zc_seen    = 0u;   /* a crossing was confirmed this step */
//		static uint8_t  ol_good_zc    = 0u;   /* consecutive steps with a confirmed crossing */
//
//
//	//grab the start times for later reference in calculations
//	uint32_t now_us = micros();
//	uint32_t now_ms = millis();
//
//	//get the duty cycle from the most recent received DSHOT throttle capture
//	g_pwm_duty = Motors_throttle_to_duty(g_throttle);
//
//	//start a state machine for the ESC
//	switch (g_esc_state)
//	{
//	    //motors are in idle
//		case(e_MotorIDLE):
//		{
//
//			//everything should be turned off
//			Motors_comparator2_disarm();
//			TIM1->CCR1 = 0u;
//			TIM1->CCR2 = 0u;
//			TIM1->CCR3 = 0u;
//			TIM1->CCER &= ~( TIM_CCER_CC1E  | TIM_CCER_CC1NE
//			                 | TIM_CCER_CC2E  | TIM_CCER_CC2NE
//			                 | TIM_CCER_CC3E  | TIM_CCER_CC3NE );
//
//			/* ===== FIX 4 + 5: clear estimator and validation counters ===== */
//				Motors_bemf_reset();
//				ol_bemf_count = 0u;
//				ol_zc_seen    = 0u;
//				ol_good_zc    = 0u;
//				settle_count  = 0u;
//
//
//
//			//check for valid movement throttle that wouldn't be a special command
//				if (g_throttle < 48u)
//				{
//				    ol_attempts = 0u;      /* throttle returned to idle, pilot re-armed */
//				}
//				else if (((now_ms - ol_retry_ms) >= OL_RETRY_COOLDOWN_MS)
//				         && (ol_attempts < OL_MAX_ATTEMPTS))
//				{
//				    g_step = 0u;
//				    align_start_ms = now_ms;
//				    g_esc_state = e_MotorALIGN;
//				    Motors_commutation_step(0u, ALIGN_DUTY);
//				    g_last_comm_us = now_us;
//				}
////			if(g_throttle >= 48u)
////			{
////				//start from the beginning of commutation coming out of idle
////				g_step = 0u;
////				align_start_ms = now_ms;
////				g_esc_state = e_MotorALIGN;
////
////				//start commutation with the known duty cycle for allignment
////				Motors_commutation_step(0u, ALIGN_DUTY);
////				g_last_comm_us = now_us;   /* ===== FIX 3 ===== */
////			}
//			break;
//		}
//
//		//motors need to be alligned
//		case(e_MotorALIGN):
//		{
//			//if the throttle a special command one idle the motors
//			if(g_throttle < 48u)
//			{
//				g_esc_state = e_MotorIDLE;
//				break;
//			}
//
//			//if the motor have been aligned
//			if((now_ms - align_start_ms) >= ALIGN_HOLD_MS)
//			{
//				ol_step_period = OPEN_LOOP_START_US;
//				ol_last_comm_us = now_us;
//			    ol_start_ms     = now_ms;      /* new */
//			    ol_fail_steps   = 0u;          /* new */
//				g_esc_state = e_MotorOPENLOOP;
//			}
//			break;
//
//		}
//
//		case(e_MotorOPENLOOP):
//		{
//			if(g_throttle < 48u)
//			{
//				g_esc_state = e_MotorIDLE;
//				break;
//			}
//
//			uint16_t ol_duty = (g_pwm_duty < ALIGN_DUTY) ? ALIGN_DUTY : g_pwm_duty;
//
//			uint32_t elapsed = now_us - ol_last_comm_us;
//
//			if(elapsed >= ol_step_period)
//			{
//				/* ===== FIX 5: score the step that just finished ===== */
//				if (ol_step_period <= OPEN_LOOP_VALIDATE_US)
//				{
//					if (ol_zc_seen)
//					{
//						if (ol_good_zc < 255u) { ol_good_zc++; }
//					}
//					else
//					{
//						ol_good_zc = 0u;   /* any miss restarts the run */
//					}
//				}
//				ol_zc_seen    = 0u;
//				ol_bemf_count = 0u;
//
//				g_step = (g_step + 1u) % 6u;
//				Motors_commutation_step(g_step, ol_duty);
//
//				/* ===== FIX 5: keep the comparator following the floating phase =====
//				 * It stays disarmed, we only poll COMP2_CSR VALUE.
//				 */
//				Motors_comparator2_set_phase(g_step);
//
//				ol_last_comm_us = now_us;
//				g_last_comm_us  = now_us;   /* ===== FIX 3 ===== */
//
//				/* ===== FIX 6: count commutations, not main-loop iterations ===== */
//				if (ol_step_period <= OPEN_LOOP_MIN_US)
//				{
//					if (settle_count < 255u) { settle_count++; }
//				    if (ol_fail_steps < 65535u) { ol_fail_steps++; }   /* new */
//				}
//
//				if(ol_step_period > OPEN_LOOP_MIN_US + OPEN_LOOP_RAMP_US)
//				{
//					ol_step_period -= OPEN_LOOP_RAMP_US;
//				}
//				else
//				{
//					ol_step_period = OPEN_LOOP_MIN_US;
//				}
//			}
//			else
//			{
//				/* ===== FIX 5: poll for a real crossing mid-step =====
//				 * Skip the first quarter of the step, that is switching noise.
//				 * Require OL_BEMF_CONFIRM consecutive agreeing samples, which is
//				 * AM32's bemfcounter / bad_count scheme in getBemfState().
//				 */
//				if ((ol_step_period <= OPEN_LOOP_VALIDATE_US)
//				    && (elapsed > (ol_step_period / 4u)))
//				{
//					if (Motors_comp_level() == Motors_comp_expected(g_step))
//					{
//						if (ol_bemf_count < 255u) { ol_bemf_count++; }
//
//						if (ol_bemf_count >= OL_BEMF_CONFIRM)
//						{
//							ol_zc_seen = 1u;
//						}
//					}
//					else
//					{
//						ol_bemf_count = 0u;
//					}
//				}
//			}
//
//			/* ===== FIX 1 + 5: handoff, gated on confirmed crossings =====
//			 * Seed the estimator from the ramp rather than a constant, and go
//			 * through the blanking path instead of arming the comparator bare.
//			 */
//			if ((ol_step_period <= OPEN_LOOP_MIN_US)
//			    && (settle_count >= OL_SETTLE_STEPS)
//			    && (ol_good_zc   >= OL_GOOD_ZC_REQUIRED))
//			{
//				settle_count  = 0u;
//				ol_good_zc    = 0u;
//				ol_bemf_count = 0u;
//				ol_zc_seen    = 0u;
//
//				g_period_filt   = ol_step_period;
//				g_period_prev   = ol_step_period;
//				g_comm_delay_us = ol_step_period / 2u;
//				g_last_zc_us    = now_us;
//				g_filter_level  = FILTER_LEVEL_START;
//				zc_count        = 0u;
//
//				Motors_comparator2_set_phase(g_step);
//
//				/* blank first, TIM14 arms the comparator when it expires */
//				g_tim14_purpose = e_TIM14_BLANK_DONE;
//				Motors_tim14_start(Motors_blank_us());
//
//				g_esc_state = e_MotorCLOSEDLOOP;
//			} else if (((ol_step_period <= OPEN_LOOP_MIN_US) && (ol_fail_steps >= OL_GIVEUP_STEPS))
//			         || ((now_ms - ol_start_ms) >= OL_GIVEUP_MS))
//			{
//			    Motors_coast();
//
//			    Motors_bemf_reset();
//			    ol_bemf_count  = 0u;
//			    ol_zc_seen     = 0u;
//			    ol_good_zc     = 0u;
//			    ol_fail_steps  = 0u;
//			    settle_count   = 0u;
//			    ol_step_period = OPEN_LOOP_START_US;
//
//			    if (ol_attempts < 255u) { ol_attempts++; }
//			    ol_retry_ms = now_ms;
//			    g_esc_state = e_MotorIDLE;
//			}
//
//			break;
//		}
//
//		//motor need to ramp in open loop until fast enough for BEMF
////		case(e_MotorOPENLOOP):
////		{
////			level = (COMP2->CSR >> 30) & 1u;
////			//HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_RESET);
////			//if the throttle is a special command kick back to idle
////			if(g_throttle < 48u)
////			{
////				g_esc_state = e_MotorIDLE;
////				break;
////			}
////
////			//setup high enough throttle to get the motor going
////			uint16_t ol_duty = (g_pwm_duty < ALIGN_DUTY) ? ALIGN_DUTY : g_pwm_duty;
////			comp_en = COMP2->CSR & COMP_CSR_EN;
////
////			uint32_t elapsed = now_us - ol_last_comm_us;
////			if(elapsed >= ol_step_period)
////			{
////				g_step = (g_step + 1u) % 6u;
////				Motors_commutation_step(g_step, ol_duty);
////				ol_last_comm_us = now_us;
////
////
////				//ramp the speed up
////				if(ol_step_period > OPEN_LOOP_MIN_US + OPEN_LOOP_RAMP_US)
////				{
////					ol_step_period -= OPEN_LOOP_RAMP_US;
////				}
////				else
////				{
////					ol_step_period = OPEN_LOOP_MIN_US;
////				}
////			}
////
////			//move to closed loop after enough speed has been gained
////			if(ol_step_period <= OPEN_LOOP_MIN_US)
////			{
////				//static uint8_t settle_count = 0;
////				settle_count++;
////				if (settle_count >= 12) {
////					settle_count        = 0;
////					g_last_zc_us        = now_us;
////					g_comm_delay_us     = OPEN_LOOP_MIN_US / 2u;
////					Motors_comparator2_set_phase(g_step);
////					Motors_comparator2_arm();
////					g_esc_state = e_MotorCLOSEDLOOP;
////				}
//////				g_last_zc_us = now_us;
//////				g_comm_delay_us = OPEN_LOOP_MIN_US / 2u;
//////				Motors_comparator2_set_phase(g_step);
//////				Motors_comparator2_arm();
//////				g_esc_state = e_MotorCLOSEDLOOP;
////			}
////
////			break;
////		}
//
//		//Motors have reached sufficient speed for the interrupt dirven BEMF commutation to take over
//		case(e_MotorCLOSEDLOOP):
//		{
//			//HAL_GPIO_WritePin(GPIOA, GPIO_PIN_0, GPIO_PIN_SET);
//
//			if (zc_count > 100u)
//					{
//						ol_attempts = 0u;
//					}
//
//
//			 if(g_throttle < 48u)
//				{
//					Motors_comparator2_disarm();
//					TIM1->CCR1 = 0u;
//					TIM1->CCR2 = 0u;
//					TIM1->CCR3 = 0u;
//					TIM1->CCER &= ~(TIM_CCER_CC1E | TIM_CCER_CC1NE
//								  | TIM_CCER_CC2E | TIM_CCER_CC2NE
//								  | TIM_CCER_CC3E | TIM_CCER_CC3NE);
//					g_esc_state    = e_MotorIDLE;
//					ol_step_period = OPEN_LOOP_START_US;
//					settle_count   = 0u;
//					g_tim14_purpose = e_TIM14_COMMUTATE;
//					break;
//				}
//
//				// Stall detection — if no ZC for too long, re-align
//				uint32_t time_since_zc = now_us - g_last_zc_us;
//				long long stall_limit   = g_comm_delay_us * STALL_TIMEOUT_MULT;
//
//				if((stall_limit > 0u) && (time_since_zc > stall_limit))
//				{
//
//					if (ol_attempts < 255u) { ol_attempts++; }
//						ol_fail_steps = 0u;
//
//					if (ol_attempts >= OL_MAX_ATTEMPTS)
//					{
//						Motors_coast();
//						g_stall_step   = g_step;
//						ol_retry_ms    = now_ms;
//						ol_step_period = OPEN_LOOP_START_US;
//						settle_count   = 0u;
//						Motors_bemf_reset();
//						ol_bemf_count  = 0u;
//						ol_zc_seen     = 0u;
//						ol_good_zc     = 0u;
//						g_esc_state    = e_MotorIDLE;
//						break;
//					}
//
//
//					Motors_comparator2_disarm();
//					TIM1->CCR1 = 0u;
//					TIM1->CCR2 = 0u;
//					TIM1->CCR3 = 0u;
//					g_stall_step = g_step;
//					g_step         = 0u;
//					align_start_ms = now_ms;
//					ol_step_period = OPEN_LOOP_START_US;
//					settle_count   = 0u;
//					g_tim14_purpose = e_TIM14_COMMUTATE;
//
//					/* ===== FIX 4 + 5: clear estimator and validation state ===== */
//										Motors_bemf_reset();
//										ol_bemf_count = 0u;
//										ol_zc_seen    = 0u;
//										ol_good_zc    = 0u;
//
//					g_esc_state    = e_MotorALIGN;
//					Motors_commutation_step(0u, ALIGN_DUTY);
//					g_last_comm_us = now_us;   /* ===== FIX 3 ===== */
//				}
//				break;
//		}
//
//
//	}
//
//}


void Main_ESCUpdate(void)
{
	static uint32_t align_start_ms  = 0u;
	static uint32_t ol_last_comm_us = 0u;
	//static uint32_t ol_step_period  = OPEN_LOOP_START_US;
	//static uint8_t  settle_count    = 0u;

	/* open-loop BEMF validation state */
	static uint8_t  ol_bemf_count = 0u;   /* consecutive confirming polls this step */
	static uint8_t  ol_zc_seen    = 0u;   /* a crossing was confirmed this step */
	//static uint8_t  ol_good_zc    = 0u;   /* consecutive steps with a confirmed crossing */

	/* give-up state: PATCH, now the file-scope ol_fail_steps / ol_start_ms /
	 * ol_retry_ms (these locals used to shadow them) */

	uint32_t now_us = micros();
	uint32_t now_ms = millis();

	g_dbg_main_loops++;   /* PATCH 3 */

	/* PATCH 5: % of CPU spent in the comparator + TIM14 ISRs. Window is
	 * measured with micros(), so it stays right even if this loop is
	 * starved and runs late. Near 100% means the interrupts no longer fit
	 * in a commutation step. */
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

	//g_pwm_duty = Motors_throttle_to_duty(g_throttle);

	static uint32_t duty_ramp_ms = 0u;
	uint16_t duty_target = Motors_throttle_to_duty(g_throttle);

	if (g_esc_state != e_MotorCLOSEDLOOP)
	{
	    g_pwm_duty = duty_target;
	}
	else if ((now_ms - duty_ramp_ms) >= 1u)
	{
	    duty_ramp_ms = now_ms;
	    if ((g_pwm_duty + DUTY_RAMP_STEP) < duty_target) { g_pwm_duty += DUTY_RAMP_STEP; }
	    else                                             { g_pwm_duty  = duty_target;    }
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

			if (g_throttle < 48u)
			{
				/* throttle back at idle, pilot re-armed */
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
			if (g_throttle < 48u)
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
			if (g_throttle < 48u)
			{
				g_esc_state = e_MotorIDLE;
				break;
			}

			//uint16_t ol_duty = (g_pwm_duty < ALIGN_DUTY) ? ALIGN_DUTY : g_pwm_duty;
			uint16_t ol_duty = OPEN_LOOP_DUTY;
			uint32_t elapsed = now_us - ol_last_comm_us;

			if (elapsed >= ol_step_period)
			{
				/* score the step that just finished */
				if (ol_step_period <= OPEN_LOOP_VALIDATE_US)
				{
					if (ol_zc_seen)
					{
						if (ol_good_zc < 255u) { ol_good_zc++; }
						if (ol_good_zc > g_dbg_best_zc) { g_dbg_best_zc = ol_good_zc; }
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
					if (settle_count  < 255u)   { settle_count++; }
					if (ol_fail_steps < 65535u) { ol_fail_steps++; }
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
						if (ol_bemf_count < 255u) { ol_bemf_count++; }
						if (ol_bemf_count >= OL_BEMF_CONFIRM) { ol_zc_seen = 1u; }
					}
					else if (lvl != 2u)
					{
						/* up/down rather than reset: one noisy sample should
						 * not discard the evidence already gathered */
						if (ol_bemf_count > 0u) { ol_bemf_count--; }
					}
				}
			}

			/* handoff, gated on confirmed crossings */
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
				g_comm_delay_us = (ol_step_period * (30u - ZC_ADVANCE_DEG)) / 60u;   /* CHANGE: match ISR formula */
				g_last_zc_us    = now_us;
				g_filter_level  = FILTER_LEVEL_START;
				zc_count        = 0u;
				g_pwm_duty = OPEN_LOOP_DUTY;

				Motors_comparator2_set_phase(g_step);

				/* blank first, TIM14 arms the comparator when it expires */
				g_tim14_purpose = e_TIM14_BLANK_DONE;
				Motors_tim14_start(Motors_blank_us());

				g_dbg_handoffs++;
				g_esc_state = e_MotorCLOSEDLOOP;
			}
			/* give up: ramp bottomed out with no handoff, or attempt ran too long */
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
			/* closed loop has proven itself, forgive past failures */
			if (zc_count > 100u)
			{
				ol_attempts = 0u;
			}

			if (g_throttle < 48u)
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
				g_dbg_gu_load   = g_dbg_isr_load_pct;   /* PATCH 5 */
			    g_dbg_giveups++;
			    if (ol_attempts < 255u) { ol_attempts++; }
			    ol_retry_ms    = now_ms;
			    ol_step_period = OPEN_LOOP_START_US;
			    settle_count   = 0u;
			    ol_fail_steps  = 0u;
			    g_esc_state    = e_MotorIDLE;
			    break;
			}

			/* stall detection: no ZC for too long */
//			uint32_t time_since_zc = now_us - g_last_zc_us;
//			uint32_t stall_limit   = g_comm_delay_us * STALL_TIMEOUT_MULT;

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

				/* otherwise re-align and try again */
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

	 if(DSohotFrameReady)
		  {

			  Throttle = 0u;
			  RxChecksum = 0u;
			  j = 0;

			  //run through the RX buffer from DMA
			  for(i = 1; i < DSHOT_RX_LEN; i+= 2)
			  {
				  /* PATCH: integer, and uint16_t so a TIM3 wrap between the two
				   * edges still gives the right width (the old int/float math
				   * went negative and decoded as 0). No soft-float in an ISR. */
				  uint16_t high = (uint16_t)(DShotRxBuf[i] - DShotRxBuf[i-1]);

				  /* PATCH: not a DSHOT pulse at this rate (or the buffer is
				   * misaligned): drop the whole frame, keep the last throttle */
				  if ((high < DSHOT_MIN_HIGH_TICKS) || (high > DSHOT_MAX_HIGH_TICKS))
				  {
					  return;
				  }

				  DecodedDShotBuf[j] = (high >= DSHOT_THRESHOLD_TICKS) ? 1u : 0u;
				  j++;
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

				  }
				  else
				  {
					  g_throttle = Throttle;
				  }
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

//uint32_t micros(void)
//{
//
//	uint32_t prim = __get_PRIMASK();
//	__disable_irq();
//
//	uint32_t of  = g_tim16_overflow;
//	uint16_t cnt = TIM16->CNT;
//
//	/* overflow already happened but its ISR has not been able to run */
//	if (TIM16->SR & TIM_SR_UIF)
//	{
//		cnt = TIM16->CNT;
//		of++;
//	}
//
//	__set_PRIMASK(prim);
//	return (of << 16) | cnt;
//
////	uint32_t of1, of2;
////	uint16_t cnt;
////
////	do {
////		of1 = g_tim16_overflow;
////		cnt = TIM16->CNT;
////		of2 = g_tim16_overflow;
////	} while (of1 != of2);   // retry if an overflow happened mid-read
////
////	return (of1 << 16) | cnt;
//}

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
