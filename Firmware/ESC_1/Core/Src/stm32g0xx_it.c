/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file    stm32g0xx_it.c
  * @brief   Interrupt Service Routines.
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
#include "stm32g0xx_it.h"
/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include "Motors.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN TD */

/* USER CODE END TD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
/* USER CODE BEGIN PV */
volatile uint32_t g_dbg_isr_in, g_dbg_gate_hold, g_dbg_confirm_bad, g_dbg_guard_out, g_dbg_bail;
volatile uint32_t g_dbg_fail_cnt, g_dbg_fail_confirms, g_dbg_fail_step;
volatile uint32_t g_dbg_fail_early, g_dbg_fail_mid, g_dbg_fail_late, g_dbg_fail_oddstep;

static uint32_t g_confirm_took_us;   //confirm time of the crossing being processed
volatile uint32_t g_dbg_isr_unarmed; //comparator IRQs taken while not armed (should stay 0)
volatile uint32_t g_dbg_isr_us_comp;  // total us in the comparator ISR (excl. nested TIM14)
volatile uint32_t g_dbg_isr_us_tim14; // total us in the TIM14 ISR
volatile uint32_t g_dbg_period_min = 0xFFFFFFFFu;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */

static void BEMF_CompIrq(void);
static void BEMF_Tim14Irq(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
extern ADC_HandleTypeDef hadc1;
extern COMP_HandleTypeDef hcomp2;
extern DMA_HandleTypeDef hdma_tim3_ch1;
extern TIM_HandleTypeDef htim2;
extern TIM_HandleTypeDef htim3;
extern TIM_HandleTypeDef htim14;
extern TIM_HandleTypeDef htim16;
/* USER CODE BEGIN EV */

/* USER CODE END EV */

/******************************************************************************/
/*           Cortex-M0+ Processor Interruption and Exception Handlers          */
/******************************************************************************/
/**
  * @brief This function handles Non maskable interrupt.
  */
void NMI_Handler(void)
{
  /* USER CODE BEGIN NonMaskableInt_IRQn 0 */

  /* USER CODE END NonMaskableInt_IRQn 0 */
  /* USER CODE BEGIN NonMaskableInt_IRQn 1 */
   while (1)
  {
  }
  /* USER CODE END NonMaskableInt_IRQn 1 */
}

/**
  * @brief This function handles Hard fault interrupt.
  */
void HardFault_Handler(void)
{
  /* USER CODE BEGIN HardFault_IRQn 0 */

  /* USER CODE END HardFault_IRQn 0 */
  while (1)
  {
    /* USER CODE BEGIN W1_HardFault_IRQn 0 */
    /* USER CODE END W1_HardFault_IRQn 0 */
  }
}

/**
  * @brief This function handles System service call via SWI instruction.
  */
void SVC_Handler(void)
{
  /* USER CODE BEGIN SVC_IRQn 0 */

  /* USER CODE END SVC_IRQn 0 */
  /* USER CODE BEGIN SVC_IRQn 1 */

  /* USER CODE END SVC_IRQn 1 */
}

/**
  * @brief This function handles Pendable request for system service.
  */
void PendSV_Handler(void)
{
  /* USER CODE BEGIN PendSV_IRQn 0 */

  /* USER CODE END PendSV_IRQn 0 */
  /* USER CODE BEGIN PendSV_IRQn 1 */

  /* USER CODE END PendSV_IRQn 1 */
}

/**
  * @brief This function handles System tick timer.
  */
void SysTick_Handler(void)
{
  /* USER CODE BEGIN SysTick_IRQn 0 */
  g_ms++;
  /* USER CODE END SysTick_IRQn 0 */
  HAL_IncTick();
  /* USER CODE BEGIN SysTick_IRQn 1 */

  /* USER CODE END SysTick_IRQn 1 */
}

/******************************************************************************/
/* STM32G0xx Peripheral Interrupt Handlers                                    */
/* Add here the Interrupt Handlers for the used peripherals.                  */
/* For the available peripheral interrupt handler names,                      */
/* please refer to the startup file (startup_stm32g0xx.s).                    */
/******************************************************************************/

/**
  * @brief This function handles DMA1 channel 1 interrupt.
  */
void DMA1_Channel1_IRQHandler(void)
{
  /* USER CODE BEGIN DMA1_Channel1_IRQn 0 */

  /* USER CODE END DMA1_Channel1_IRQn 0 */
  HAL_DMA_IRQHandler(&hdma_tim3_ch1);
  /* USER CODE BEGIN DMA1_Channel1_IRQn 1 */

  /* USER CODE END DMA1_Channel1_IRQn 1 */
}

/**
  * @brief This function handles ADC1, COMP1 and COMP2 interrupts (COMP interrupts through EXTI lines 17 and 18).
  */
void ADC1_COMP_IRQHandler(void)
{
  /* USER CODE BEGIN ADC1_COMP_IRQn 0 */
	{

		const uint16_t t_in   = (uint16_t)TIM16->CNT;
		const uint32_t t14_in = g_dbg_isr_us_tim14;
		BEMF_CompIrq();
		const uint32_t spent  = (uint16_t)((uint16_t)TIM16->CNT - t_in);
		const uint32_t nested = g_dbg_isr_us_tim14 - t14_in;
		g_dbg_isr_us_comp += (spent > nested) ? (spent - nested) : 0u;
	}
	return;
  /* USER CODE END ADC1_COMP_IRQn 0 */
  HAL_ADC_IRQHandler(&hadc1);
  HAL_COMP_IRQHandler(&hcomp2);
  /* USER CODE BEGIN ADC1_COMP_IRQn 1 */

  /* USER CODE END ADC1_COMP_IRQn 1 */
}

/**
  * @brief This function handles TIM2 global interrupt.
  */
void TIM2_IRQHandler(void)
{
  /* USER CODE BEGIN TIM2_IRQn 0 */

  /* USER CODE END TIM2_IRQn 0 */
  HAL_TIM_IRQHandler(&htim2);
  /* USER CODE BEGIN TIM2_IRQn 1 */

  /* USER CODE END TIM2_IRQn 1 */
}

/**
  * @brief This function handles TIM3 global interrupt.
  */
void TIM3_IRQHandler(void)
{
  /* USER CODE BEGIN TIM3_IRQn 0 */

  /* USER CODE END TIM3_IRQn 0 */
  HAL_TIM_IRQHandler(&htim3);
  /* USER CODE BEGIN TIM3_IRQn 1 */

  /* USER CODE END TIM3_IRQn 1 */
}

/**
  * @brief This function handles TIM14 global interrupt.
  */
void TIM14_IRQHandler(void)
{
  /* USER CODE BEGIN TIM14_IRQn 0 */
	{

		const uint16_t t_in = (uint16_t)TIM16->CNT;
		BEMF_Tim14Irq();
		g_dbg_isr_us_tim14 += (uint16_t)((uint16_t)TIM16->CNT - t_in);
	}
	return;
  /* USER CODE END TIM14_IRQn 0 */
  HAL_TIM_IRQHandler(&htim14);
  /* USER CODE BEGIN TIM14_IRQn 1 */

  /* USER CODE END TIM14_IRQn 1 */
}

/**
  * @brief This function handles TIM16 global interrupt.
  */
void TIM16_IRQHandler(void)
{
  /* USER CODE BEGIN TIM16_IRQn 0 */
	{

		uint32_t prim = __get_PRIMASK();
		__disable_irq();
		TIM16->SR = ~TIM_SR_UIF;
		g_tim16_overflow++;
		__set_PRIMASK(prim);
	}
	return;
  /* USER CODE END TIM16_IRQn 0 */
  HAL_TIM_IRQHandler(&htim16);
  /* USER CODE BEGIN TIM16_IRQn 1 */

  /* USER CODE END TIM16_IRQn 1 */
}

/* USER CODE BEGIN 1 */

static void BEMF_CompIrq(void)
{


	 uint32_t rpr = EXTI->RPR1 & (1UL << 18);
	    uint32_t fpr = EXTI->FPR1 & (1UL << 18);

	    if (!rpr && !fpr) return;


	    if (g_tim14_purpose != e_TIM14_ZC_TIMEOUT)
	    {
	        EXTI->RPR1 = (1UL << 18);
	        EXTI->FPR1 = (1UL << 18);
	        g_dbg_isr_unarmed++;
	        return;
	    }

	    g_dbg_isr_in++;

	    const uint8_t expected = Motors_comp_expected(g_step);
	    uint32_t now = micros();
	    const uint8_t  step_at_entry = g_step;       // detect TIM14 commutating under us
	    const uint32_t blank = Motors_blank_us();



	    int32_t comm_delta = (int32_t)(now - g_last_comm_us);
		if ((comm_delta >= 0) && ((uint32_t)comm_delta < blank))


	    {
	        if (Motors_comp_level() != expected)
	        {
	            EXTI->RPR1 = (1UL << 18);
	            EXTI->FPR1 = (1UL << 18);
	            g_zc_rejected++;
	        }
	        else
			{
				g_dbg_gate_hold++;   //level already crossed inside the gate, flag left pending
			}

	        return;
	    }



	    {

	        uint8_t        confirms = 0u;
	        uint8_t        strikes  = 0u;
	        (void)strikes;                                              /* unused unless BEMF_CONFIRM_UPDOWN */
	        uint8_t        bad      = 0u;
	        const uint8_t  level    = g_filter_level;                   /* read once */
	        const uint16_t budget   = (uint16_t)(ZC_CONFIRM_BASE_US
	                                  + ((uint16_t)level * ZC_CONFIRM_US_PER_SAMPLE));
	        const uint16_t t0       = (uint16_t)TIM16->CNT;            /* 1 MHz, 16-bit wrap-safe */
	        uint16_t       guard    = 0u;
	        while (confirms < level)
	        {

	            if (((uint16_t)((uint16_t)TIM16->CNT - t0) > budget)
	             || (++guard > ZC_SAMPLE_GUARD))
	            {
	                bad = 1u;
	                g_dbg_guard_out++;
	                break;
	            }
	            if (!Motors_quiet_window())
	            {
	            	continue;
	            }
	            uint8_t lvl = Motors_comp_level();
	            if (!Motors_quiet_window())
	            {
	            	continue; // window closed during the read: discard */
	            }

	            if (lvl == expected)
	            {
	                confirms++;
	            }
#if BEMF_CONFIRM_UPDOWN
	            else if (confirms > 0u)
	            {
	                confirms--;              // one noisy sample does not erase the crossing
	            }
	            else if (++strikes >= 2u)
#else
	            else
#endif
	            {
	                bad = 1u;    // never crossed: switching glitch
	                g_dbg_confirm_bad++;
	                g_dbg_fail_confirms = confirms;
	                g_dbg_fail_step     = g_step;
	                {
	                    uint32_t c = TIM1->CNT, d = TIM1->CCR5;
	                    if (c >= d)
	                    {
	                    	g_dbg_fail_late++;
	                    }
	                    else if (c < (d >> 1))
	                    {
	                    	g_dbg_fail_early++;
	                    }
	                    else
	                    {
	                    	g_dbg_fail_mid++;
	                    }
	                }
	                if (g_step & 1u)
	                {
	                	g_dbg_fail_oddstep++;
	                }
	                break;
	            }
	        }


	        if (bad)
	        {
	            EXTI->RPR1 = (1UL << 18);
	            EXTI->FPR1 = (1UL << 18);
	            g_zc_rejected++;
	            return;
	        }

	        g_confirm_took_us = (uint16_t)((uint16_t)TIM16->CNT - t0);

	    }


	    __disable_irq();
	    if ((g_step != step_at_entry) || (g_tim14_purpose != e_TIM14_ZC_TIMEOUT))
	    {
	        EXTI->RPR1 = (1UL << 18);
	        EXTI->FPR1 = (1UL << 18);
	        g_zc_rejected++;
	        g_dbg_bail++;
	        __enable_irq();
	        return;
	    }
	    // cancel the pending ZC timeout
	    TIM14->CR1 &= ~TIM_CR1_CEN;
	    TIM14->SR   = 0u;
	    NVIC_ClearPendingIRQ(TIM14_IRQn);
	    g_tim14_purpose = e_TIM14_COMMUTATE;
	    __enable_irq();

	    // accepted from here down
	    EXTI->RPR1 = (1UL << 18);
	    EXTI->FPR1 = (1UL << 18);
	    Motors_comparator2_disarm();

	    if (g_confirm_took_us > g_dbg_confirm_us_max)
	    {
	    	g_dbg_confirm_us_max = g_confirm_took_us;
	    }


	    if ((uint32_t)comm_delta < (g_arm_offset_us + PWM_PERIOD_US + 5u))
	    {
	    	g_dbg_zc_at_arm++;
	    }

		zc_count++;
		g_dbg_zc_total++;
		g_miss_run = 0u;
		g_dbg_zc_offset = (uint32_t)comm_delta;   // commutation -> accepted ZC
		if ((uint32_t)comm_delta < g_dbg_off_min)
		{
			g_dbg_off_min = (uint32_t)comm_delta;
		}
		if ((uint32_t)comm_delta > g_dbg_off_max)
		{
			g_dbg_off_max = (uint32_t)comm_delta;
		}


	    uint32_t period = now - g_last_zc_us;
	    g_last_zc_us = now;


	    if (g_period_filt == 0u)
	    {
	        g_period_filt = period;
	        g_period_prev = period;
	    }
	    else if (!g_period_valid)
		{
			// measured from a timeout instant, not from a crossing
			g_period_valid = 1u;
		}
	    else
		{

			uint32_t p  = period;
			uint32_t hi = g_period_filt * ZC_MAX_PERIOD_MULT;
			uint32_t lo = g_period_filt / ZC_MAX_PERIOD_MULT;

			if (p > hi)
			{
				p = hi;
				g_zc_rejected++;
			}
			else if (p < lo)
			{
				p = lo;
				g_zc_rejected++;
			}

			g_period_filt = (g_period_filt + ((g_period_prev + p) >> 1)) >> 1;
			g_period_prev = p;
		}


	    g_comm_delay_us = ZC_COMM_DELAY(g_period_filt);
	    if (g_period_filt < g_dbg_period_min) { g_dbg_period_min = g_period_filt; }

	    if (g_comm_delay_us < ZC_MIN_DELAY_US)   { g_comm_delay_us = ZC_MIN_DELAY_US; }
	    if (g_comm_delay_us > 3000u) { g_comm_delay_us = 3000u; }

	    Motors_update_filter_level();

	    {
	        uint32_t spent = micros() - now;
	        uint32_t wait  = (g_comm_delay_us > (spent + 5u)) ? (g_comm_delay_us - spent) : 5u;
	        Motors_tim14_start(wait);
	    }
	    return;


}


static void BEMF_Tim14Irq(void)
{


  //clear update flag
  TIM14->CR1 &= ~TIM_CR1_CEN;
  TIM14->SR &= ~TIM_SR_UIF;
    tim14_count++;

    if (g_tim14_purpose == e_TIM14_COMMUTATE)
    {
        Motors_do_commutate();
    }
    else if (g_tim14_purpose == e_TIM14_BLANK_DONE)
    {
        const uint32_t since = micros() - g_last_comm_us;
        const uint8_t  exp   = Motors_comp_expected(g_step);

#if BEMF_DEMAG_WAIT

        const uint8_t lvl = Motors_comp_read_quiet();
        uint32_t cap = g_period_filt >> 2;
        if (cap > DEMAG_MAX_US) { cap = DEMAG_MAX_US; }

        if ((lvl == exp) && (since < cap))
        {
            g_demag_waiting = 1u;
            g_dbg_demag_ext++;
            Motors_tim14_start(DEMAG_RECHECK_US);       // purpose stays BLANK_DONE
            return;
        }
        if (g_demag_waiting && (lvl != exp))
        {
            // it cleared: that really was demag, and this is how long it lasted
            if (since > g_dbg_demag_max_us)
            {
            	g_dbg_demag_max_us = since;
            }
        }
        g_demag_waiting = 0u;
        const uint8_t crossed = (lvl == exp) ? 1u : 0u;
#else
        /* original: two raw reads right at the end of blanking */
        const uint8_t crossed = ((Motors_comp_level() == exp) && (Motors_comp_level() == exp)) ? 1u : 0u;
#endif

        g_arm_offset_us = since;
        if (since > g_dbg_arm_max_us)
        {
        	g_dbg_arm_max_us = since;
        }

        Motors_comparator2_arm();
        g_tim14_purpose = e_TIM14_ZC_TIMEOUT;
        Motors_tim14_start(Motors_zc_timeout_us(since));

        if (crossed)
        {
#if BEMF_PRECROSS_NO_CUT

#else

            g_period_filt -= (g_period_filt >> 4);
            if (g_period_filt < ZC_MIN_PERIOD_US)
            {
            	g_period_filt = ZC_MIN_PERIOD_US;
            }
            g_period_prev  = g_period_filt;
#endif
            g_period_valid = 0u;              // the accept time is not a measurement
            EXTI->SWIER1   = (1UL << 18);     // comparator ISR runs next and confirms
            g_dbg_pre_crossed++;
        }
    }
    else // e_TIM14_ZC_TIMEOUT: no crossing arrived, keep turning on the estimate
    {
        Motors_comparator2_disarm();

        g_dbg_missed++;
        g_miss_run++;

        g_last_zc_us = micros();   //keeps the stall detector from firing
        g_period_valid = 0u;
        g_period_filt += (g_period_filt >> 4);
        if (g_period_filt > 3000u)
        {
        	g_period_filt = 3000u;
        }
        g_period_prev = g_period_filt;

        if (g_miss_run >= ZC_MAX_MISSES)
        {
            Motors_coast();
            //g_esc_state = e_MotorIDLE;
        }
        else
        {
            Motors_do_commutate();
        }
    }


    return;
}

/* USER CODE END 1 */
