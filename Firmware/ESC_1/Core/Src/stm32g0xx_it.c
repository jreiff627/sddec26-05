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
/* PATCH: g_dbg_pre_crossed moved to Motors.c (declared in Motors.h) */
static uint32_t g_confirm_took_us;   /* PATCH 3: confirm time of the crossing being processed */
volatile uint32_t g_dbg_isr_unarmed; /* PATCH 4: comparator IRQs taken while not armed (should stay 0) */
volatile uint32_t g_dbg_isr_us_comp;  /* PATCH 5: total us in the comparator ISR (excl. nested TIM14) */
volatile uint32_t g_dbg_isr_us_tim14; /* PATCH 5: total us in the TIM14 ISR */
volatile uint32_t g_dbg_period_min = 0xFFFFFFFFu;
/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
/* USER CODE BEGIN PFP */
/* PATCH 5: ISR bodies moved into these (unchanged), so the handlers can time them */
static void BEMF_CompIrq(void);
static void BEMF_Tim14Irq(void);

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/* External variables --------------------------------------------------------*/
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
		/* PATCH 5: CPU-time meter. Time spent in the comparator ISR, minus any
		 * TIM14 that pre-empted it (TIM14 counts its own time). */
		const uint16_t t_in   = (uint16_t)TIM16->CNT;
		const uint32_t t14_in = g_dbg_isr_us_tim14;
		BEMF_CompIrq();
		const uint32_t spent  = (uint16_t)((uint16_t)TIM16->CNT - t_in);
		const uint32_t nested = g_dbg_isr_us_tim14 - t14_in;
		g_dbg_isr_us_comp += (spent > nested) ? (spent - nested) : 0u;
	}
	return;
  /* USER CODE END ADC1_COMP_IRQn 0 */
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
		/* PATCH 5: CPU-time meter (TIM14 is priority 0, nothing pre-empts it
		 * except TIM2 at the same level, which cannot) */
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
		/* PATCH 5: clear-and-count must be atomic. TIM14 (priority 0) can
		 * pre-empt this handler. If it landed between the flag clear and the
		 * increment, micros() saw UIF already cleared but the overflow count
		 * not yet bumped, and returned a time 65.536 ms in the PAST. Your
		 * g_dbg_arm_max_us = 0xFFFF0015 (= -65536 + 21 us) is that event.
		 * A stamp like that in g_last_zc_us trips the stall detector
		 * (straight back to ALIGN); in g_last_comm_us it forces a miss. */
		uint32_t prim = __get_PRIMASK();
		__disable_irq();
		TIM16->SR = ~TIM_SR_UIF;          /* rc_w0: clears UIF only (no read-modify-write) */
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

/* PATCH 5: the comparator ISR body, moved verbatim from ADC1_COMP_IRQHandler */
static void BEMF_CompIrq(void)
{


	 uint32_t rpr = EXTI->RPR1 & (1UL << 18);
	    uint32_t fpr = EXTI->FPR1 & (1UL << 18);

	    if (!rpr && !fpr) return;

	    /* PATCH 4: only do work while armed for a crossing. Outside of that
	     * the commit check further down rejects the edge anyway, so this
	     * changes no outcome; it just skips the confirm loop. */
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
	    const uint8_t  step_at_entry = g_step;       /* CHANGE: detect TIM14 commutating under us */
	    const uint32_t blank = Motors_blank_us();    /* CHANGE: same window that armed us */

	    /* ===== FIX 3a: speed-proportional time gate =====
	     *
	     * A crossing arriving sooner than half the expected commutation delay is
	     * switching noise, not BEMF. If the comparator has already snapped back
	     * to the pre-crossing level it was a glitch, so clear it. If it is still
	     * sitting at the crossed level we leave the flag pending so the interrupt
	     * re-enters and gets re-evaluated once the gate expires. This is AM32's
	     * behaviour in Mcu/g071/Src/stm32g0xx_it.c.
	     */
	    //if ((now - g_last_comm_us) < (g_comm_delay_us / ZC_GATE_DIV))
	    int32_t comm_delta = (int32_t)(now - g_last_comm_us);
		if ((comm_delta >= 0) && ((uint32_t)comm_delta < blank))   /* CHANGE: gate = blanking window */
//	    int32_t comm_delta = (int32_t)(now - g_last_comm_us);
//
//	    /* A negative delta means TIM14 committed a new commutation while this
//	     * handler was mid-flight. The crossing belongs to the step that just
//	     * ended, not the one starting, so discard it rather than credit it to
//	     * the wrong step and poison the period estimate. */
//	    if (comm_delta < 0)
//	    {
//	        EXTI->RPR1 = (1UL << 18);
//	        EXTI->FPR1 = (1UL << 18);
//	        g_zc_rejected++;
//	        return;
//	    }
//
//	    if ((uint32_t)comm_delta < (g_comm_delay_us / ZC_GATE_DIV))
	    {
	        if (Motors_comp_level() != expected)
	        {
	            EXTI->RPR1 = (1UL << 18);
	            EXTI->FPR1 = (1UL << 18);
	            g_zc_rejected++;
	        }
	        else
			{
				g_dbg_gate_hold++;   /* level already crossed inside the gate, flag left pending */
			}

	        return;
	    }

	    /* ===== FIX 3b: N consecutive confirming samples =====
	     * Any disagreement means we bail out and stay armed.
	     */
//	    for (uint8_t i = 0u; i < g_filter_level; i++)
	    {
	    /* PATCH: confirming samples, taken away from PWM edges, counted up
	     * and down instead of bailing on the first disagreement.
	     *
	     * The old loop threw a real crossing away on one noisy sample. If
	     * the comparator then sat steadily at the crossed level, nothing
	     * re-triggered until the next PWM switching glitch, 16-50 us later
	     * at 20 kHz, which at a ~71 us step is most of the margin.
	     *
	     * Now a bad sample only cancels one good one. We still bail fast on
	     * a switching glitch: if the first two quiet samples disagree with
	     * no good evidence yet, the phase was never crossed. Bounded in
	     * TIM16 time so a comparator chattering right at threshold cannot
	     * hold us here.
	     *
	     * PATCH 2: the bound scales with the number of samples wanted.
	     * Round 1's flat 20 us could not fit 12 samples, so every crossing
	     * after handoff ran out the clock (g_dbg_guard_out) and was thrown
	     * away: 8 misses, coast, retry, 5 attempts, stop. */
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
	            /* PATCH 4: the time budget alone was not a guaranteed exit. If
	             * TIM16 is stopped it never expires, and if TIM1 is stopped no
	             * quiet window ever opens, so the loop spun forever. Your
	             * original iteration guard is back as a hard backstop. */
	            if (((uint16_t)((uint16_t)TIM16->CNT - t0) > budget)
	             || (++guard > ZC_SAMPLE_GUARD))
	            {
	                bad = 1u;
	                g_dbg_guard_out++;
	                break;
	            }
	            if (!Motors_quiet_window())      { continue; }
	            uint8_t lvl = Motors_comp_level();
	            if (!Motors_quiet_window())      { continue; }   /* window closed during the read: discard */

	            if (lvl == expected)
	            {
	                confirms++;
	            }
#if BEMF_CONFIRM_UPDOWN
	            else if (confirms > 0u)
	            {
	                confirms--;              /* one noisy sample does not erase the crossing */
	            }
	            else if (++strikes >= 2u)
#else
	            else                         /* original: any disagreement rejects */
#endif
	            {
	                bad = 1u;                /* never crossed: switching glitch */
	                g_dbg_confirm_bad++;
	                g_dbg_fail_confirms = confirms;
	                g_dbg_fail_step     = g_step;
	                {
	                    uint32_t c = TIM1->CNT, d = TIM1->CCR5;
	                    if (c >= d)              { g_dbg_fail_late++;  }
	                    else if (c < (d >> 1))   { g_dbg_fail_early++; }
	                    else                     { g_dbg_fail_mid++;   }
	                }
	                if (g_step & 1u) { g_dbg_fail_oddstep++; }
	                break;
	            }
	        }
//	        while (confirms < g_filter_level)
//	        {
//	            if (++guard > ZC_SAMPLE_GUARD)
//	            {
//	            	bad = 1u;
//	            	g_dbg_guard_out++;
//	            	break;
//	            }
//	            if (!Motors_pwm_window())      { continue; }
//
//	            if (Motors_comp_level() != expected)
//	            {
//	            	bad = 1u;
//	            	g_dbg_confirm_bad++;
//	            	g_dbg_fail_cnt      = TIM1->CNT;   /* where in the PWM period it failed */
//					g_dbg_fail_confirms = confirms;    /* how many good samples came first */
//					g_dbg_fail_step     = g_step;
//	            	break;
//	            }
//	            confirms++;
//	        }

	        if (bad)
	        {
	            EXTI->RPR1 = (1UL << 18);
	            EXTI->FPR1 = (1UL << 18);
	            g_zc_rejected++;
	            return;
	        }

	        g_confirm_took_us = (uint16_t)((uint16_t)TIM16->CNT - t0);   /* PATCH 3: logged only if committed */
//	        if (Motors_comp_level() != expected)
//	        {
//	            EXTI->RPR1 = (1UL << 18);
//	            EXTI->FPR1 = (1UL << 18);
//	            g_zc_rejected++;
//	            return;
//	        }
	    }

	    /* CHANGE: commit atomically. TIM14 (priority 0) can time out and
	     * commutate while the confirm loop above is spinning. If it did,
	     * this crossing belongs to a step that is already gone, and stopping
	     * TIM14 here would kill the new step's blanking timer. */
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
	    /* cancel the pending ZC timeout */
	    TIM14->CR1 &= ~TIM_CR1_CEN;
	    TIM14->SR   = 0u;
	    NVIC_ClearPendingIRQ(TIM14_IRQn);
	    g_tim14_purpose = e_TIM14_COMMUTATE;
	    __enable_irq();

	    /* accepted from here down */
	    EXTI->RPR1 = (1UL << 18);
	    EXTI->FPR1 = (1UL << 18);
	    Motors_comparator2_disarm();

	    /* PATCH 3: confirm time, recorded only for crossings that were actually
	     * committed. Round 2 logged it before the step-changed check, so a
	     * confirm that was pre-empted by a TIM14 timeout and then bailed could
	     * show up here (that is where your 64 us came from). */
	    if (g_confirm_took_us > g_dbg_confirm_us_max) { g_dbg_confirm_us_max = g_confirm_took_us; }

	    /* CHANGE: diagnostic. A crossing accepted within one PWM period of
	     * arming probably happened during blanking (we are late) or is the
	     * demag clamp. If this climbs, commutation is lagging the rotor. */
	    /* PATCH: arming can now be later than blank (demag re-checks), so measure
	     * from the actual arm time, and use the real PWM period, not 50 us. */
	    if ((uint32_t)comm_delta < (g_arm_offset_us + PWM_PERIOD_US + 5u)) { g_dbg_zc_at_arm++; }

		zc_count++;
		g_dbg_zc_total++;
		g_miss_run = 0u;
		g_dbg_zc_offset = (uint32_t)comm_delta;   /* commutation -> accepted ZC */
		if ((uint32_t)comm_delta < g_dbg_off_min) { g_dbg_off_min = (uint32_t)comm_delta; }
		if ((uint32_t)comm_delta > g_dbg_off_max) { g_dbg_off_max = (uint32_t)comm_delta; }

//	    Motors_comparator2_disarm();
//	    zc_count++;
//	    g_dbg_zc_total++;

	    /* ===== FIX 4: plausibility check, then IIR filter =====
	     * Never clamp a bad measurement into g_comm_delay_us, because
	     * stall_limit is derived from it and a clamp collapses the stall window.
	     */
	    uint32_t period = now - g_last_zc_us;
	    g_last_zc_us = now;

//	    if (g_period_filt == 0u)
//	    {
//	        g_period_filt = period;
//	        g_period_prev = period;
//	    }
//	    else if (period < (g_period_filt / ZC_MIN_PERIOD_DIV))
//	    {
//	        /* implausibly short, keep the previous estimate rather than poison it */
//	        g_zc_rejected++;
//	    }
//	    else
//	    {
//	        /* AM32: interval = (interval + ((last + this) >> 1)) >> 1 */
//	        g_period_filt = (g_period_filt + ((g_period_prev + period) >> 1)) >> 1;
//	        g_period_prev = period;
//	    }

	    if (g_period_filt == 0u)
	    {
	        g_period_filt = period;
	        g_period_prev = period;
	    }
	    else if (!g_period_valid)
		{
			/* measured from a timeout instant, not from a crossing */
			g_period_valid = 1u;
		}
	    else
		{
			/* Rate-limit in BOTH directions. The old code only rejected short
			 * intervals below filt/4, so a 0.75x error compounded freely: each
			 * false crossing shortened the estimate, which shortened blanking,
			 * which produced the next false crossing. */
			uint32_t p  = period;
			uint32_t hi = g_period_filt * ZC_MAX_PERIOD_MULT;
			uint32_t lo = g_period_filt / ZC_MAX_PERIOD_MULT;

			if (p > hi)      { p = hi; g_zc_rejected++; }
			else if (p < lo) { p = lo; g_zc_rejected++; }

			g_period_filt = (g_period_filt + ((g_period_prev + p) >> 1)) >> 1;
			g_period_prev = p;
		}
//	    else if (period < (g_period_filt / ZC_MIN_PERIOD_DIV))
//	    {
//	        g_zc_rejected++;
//	    }
//	    else
//	    {
//	        /* Clamp the growth rate. A single long interval must not be able
//	         * to double the estimate, because blanking scales with it and an
//	         * inflated blank hides the next crossing. 2x per step still
//	         * tracks any real deceleration. */
//	        uint32_t p = period;
//	        uint32_t hi = g_period_filt * ZC_MAX_PERIOD_MULT;
//
//	        if (p > hi)
//	        {
//	            p = hi;
//	            g_zc_rejected++;
//	        }
//
//	        g_period_filt = (g_period_filt + ((g_period_prev + p) >> 1)) >> 1;
//	        g_period_prev = p;
//	    }

	    /* CHANGE: commutate (30 - advance) deg after the crossing, was exactly 30 */
	    g_comm_delay_us = ZC_COMM_DELAY(g_period_filt);   /* PATCH 5: was "* (30 - adv) / 60u" */
	    if (g_period_filt < g_dbg_period_min) { g_dbg_period_min = g_period_filt; }

	    if (g_comm_delay_us < ZC_MIN_DELAY_US)   { g_comm_delay_us = ZC_MIN_DELAY_US; }
	    if (g_comm_delay_us > 3000u) { g_comm_delay_us = 3000u; }

	    Motors_update_filter_level();
	    /* CHANGE: measure the delay from the crossing (now), not from here.
	     * Previously the confirm-loop time was added on top of comm_delay. */
	    {
	        uint32_t spent = micros() - now;
	        uint32_t wait  = (g_comm_delay_us > (spent + 5u)) ? (g_comm_delay_us - spent) : 5u;
	        Motors_tim14_start(wait);
	    }
	    return;

//		uint32_t rpr = EXTI->RPR1 & (1UL << 18);
//	    uint32_t fpr = EXTI->FPR1 & (1UL << 18);
//
//	    if (!rpr && !fpr) return;
//
//	    EXTI->RPR1 = (1UL << 18);
//	    EXTI->FPR1 = (1UL << 18);
//
//
//
//
//		const s_CommutationStep *s = &COMMUTATION_TABLE[g_step];
//
//		uint8_t edge_is_rising = rpr ? 1U : 0U;
//
//		    /* Only process if this is the correct crossing direction for this step */
//		    //if (edge_is_rising == s->ZeroCrossingRising) return; //!=
//
//		Motors_comparator2_disarm();
//
//		zc_count++;
//
//		uint32_t now = micros();
//		uint32_t period = now - g_last_zc_us;
//		g_last_zc_us = now;
//
//		g_comm_delay_us = period/2u;
//		if(g_comm_delay_us < 50u)
//		{
//			g_comm_delay_us = 50u;
//		}
//
//		if(g_comm_delay_us > 3000u)
//		{
//			g_comm_delay_us = 3000u;
//		}
//
//		Motors_tim14_start(g_comm_delay_us);
//		return;
}

/* PATCH 5: the TIM14 ISR body, moved verbatim from TIM14_IRQHandler */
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
        /* PATCH 3: short demag wait. Re-check with a quiet-window read while
         * the floating phase still reads "crossed", for at most
         * min(DEMAG_MAX_US, step/4) after commutation. Round 1 waited up to
         * half a step, which made every rotor-ahead step commutate ~22 deg
         * late; this caps the extra lateness at a few degrees. */
        const uint8_t lvl = Motors_comp_read_quiet();
        uint32_t cap = g_period_filt >> 2;
        if (cap > DEMAG_MAX_US) { cap = DEMAG_MAX_US; }

        if ((lvl == exp) && (since < cap))
        {
            g_demag_waiting = 1u;
            g_dbg_demag_ext++;
            Motors_tim14_start(DEMAG_RECHECK_US);       /* purpose stays BLANK_DONE */
            return;
        }
        if (g_demag_waiting && (lvl != exp))
        {
            /* it cleared: that really was demag, and this is how long it lasted */
            if (since > g_dbg_demag_max_us) { g_dbg_demag_max_us = since; }
        }
        g_demag_waiting = 0u;
        const uint8_t crossed = (lvl == exp) ? 1u : 0u;
#else
        /* original: two raw reads right at the end of blanking */
        const uint8_t crossed = ((Motors_comp_level() == exp) && (Motors_comp_level() == exp)) ? 1u : 0u;
#endif

        g_arm_offset_us = since;
        if (since > g_dbg_arm_max_us) { g_dbg_arm_max_us = since; }

        Motors_comparator2_arm();
        g_tim14_purpose = e_TIM14_ZC_TIMEOUT;
        Motors_tim14_start(Motors_zc_timeout_us(since));

        if (crossed)
        {
#if BEMF_PRECROSS_NO_CUT
            /* PATCH 6: take the crossing now, but do not touch the estimate.
             * Your 1400 give-up recorded g_dbg_gu_period = 48: that is the
             * 30-32 us floor plus eight +1/16 misses, so just before the
             * failure the estimate was under half the real step. The original
             * cut below ratchets: each one also overwrites g_period_prev and
             * voids the next measurement, so a run of late commutations walks
             * the estimate to the floor with nothing pulling it back. Then the
             * 1.25-step timeout fires before the real crossing, 8 times. */
#else
            /* your original pre-crossed path: rotor is ahead, pull the
             * estimate in by 1/16 so the drive speeds up, and take the
             * crossing now */
            g_period_filt -= (g_period_filt >> 4);
            if (g_period_filt < ZC_MIN_PERIOD_US) { g_period_filt = ZC_MIN_PERIOD_US; }
            g_period_prev  = g_period_filt;
#endif
            g_period_valid = 0u;              /* the accept time is not a measurement */
            EXTI->SWIER1   = (1UL << 18);     /* comparator ISR runs next and confirms */
            g_dbg_pre_crossed++;
        }
    }
    else /* e_TIM14_ZC_TIMEOUT: no crossing arrived, keep turning on the estimate */
    {
        Motors_comparator2_disarm();

        g_dbg_missed++;
        g_miss_run++;

        g_last_zc_us = micros();   /* keeps the stall detector from firing */
        g_period_valid = 0u;
        g_period_filt += (g_period_filt >> 4);
        if (g_period_filt > 3000u) { g_period_filt = 3000u; }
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


//    if (g_tim14_purpose == e_TIM14_COMMUTATE)
//    {
//        g_step = (g_step + 1u) % 6u;
//        Motors_commutation_step(g_step, g_pwm_duty);
//        Motors_comparator2_set_phase(g_step);
//
//        /* ===== FIX 3: reference point for the time gate ===== */
//                g_last_comm_us = micros();
//
//        g_tim14_purpose = e_TIM14_BLANK_DONE;
//        /* ===== FIX 2: was Motors_tim14_start(BEMF_BLANK_US) ===== */
//               Motors_tim14_start(Motors_blank_us());
//       // Motors_tim14_start(BEMF_BLANK_US);   // schedule end of blanking, non-blocking
//    }
//    else /* e_TIM14_BLANK_DONE */
//    {
//        Motors_comparator2_arm();
//        g_tim14_purpose = e_TIM14_COMMUTATE;
//    }
    return;
}

/* USER CODE END 1 */
