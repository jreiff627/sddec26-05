////////////////////////////////////////
// Motor commutation implementations
//
//
//
// Initial Design by PZ 7/11/26
////////////////////////////////////////

#include "Motors.h"
#include "tim.h"

//Mux select values from RM044 for COMP2_INM page 442
//chrome-extension://efaidnbmnnnibpcajpcglclefindmkaj/https://www.st.com/resource/en/reference_manual/rm0444-stm32g0x1-advanced-armbased-32bit-mcus-stmicroelectronics.pdf
#define COMP2_SEL_ACOMP 0b0111 //pin PB7
#define COMP2_SEL_BCOMP 0b0110 //pin PB3
#define COMP2_SEL_CCOMP 0b1000 //pin PA2
#define COMP2_SEL_BEMFREF 0b10 //pin PA3


volatile uint8_t g_step = 0u;
volatile uint16_t g_pwm_duty = 0u;
volatile uint32_t  g_last_zc_us = 0u;
volatile uint32_t  g_comm_delay_us = 0u;
volatile uint16_t  g_throttle = 0u;
volatile e_MotorState  g_esc_state = e_MotorIDLE;
volatile uint32_t g_ms;
volatile uint32_t zc_count = 0;
volatile uint32_t tim14_count = 0;
volatile uint32_t start_count = 0;
volatile e_Tim14Purpose g_tim14_purpose = e_TIM14_COMMUTATE;
volatile uint32_t g_tim16_overflow = 0;
volatile uint32_t g_stall_step = 0;

/* ===== FIX 3 + 4: new state ===== */
volatile uint32_t g_last_comm_us = 0u;
volatile uint32_t g_period_filt  = 0u;
volatile uint32_t g_period_prev  = 0u;
volatile uint8_t  g_filter_level = FILTER_LEVEL_START;
volatile uint32_t g_zc_rejected  = 0u;

volatile uint32_t g_dbg_zc_total = 0u;
volatile uint32_t g_dbg_handoffs = 0u;
volatile uint32_t g_dbg_stalls   = 0u;
volatile uint32_t g_dbg_giveups  = 0u;
volatile uint8_t  g_dbg_best_zc  = 0u;

volatile uint32_t g_dbg_missed = 0u;
volatile uint32_t g_miss_run   = 0u;
volatile uint8_t g_period_valid = 1u;
volatile uint32_t g_dbg_zc_offset = 0u;

volatile uint32_t g_dbg_off_min = 0xFFFFFFFFu;
volatile uint32_t g_dbg_off_max = 0u;
volatile uint32_t g_dbg_zc_at_arm = 0u;   /* CHANGE */
volatile uint32_t g_dbg_pre_crossed = 0u; /* PATCH: moved here from stm32g0xx_it.c */
volatile uint32_t g_dbg_demag_ext   = 0u; /* PATCH */
volatile uint32_t g_dbg_arm_max_us  = 0u; /* PATCH */
volatile uint32_t g_arm_offset_us   = 0u; /* PATCH */
volatile uint32_t g_dbg_confirm_us_max = 0u; /* PATCH 2 */
volatile uint32_t g_dbg_demag_max_us   = 0u; /* PATCH 3 */
volatile uint8_t  g_demag_waiting      = 0u; /* PATCH 3 */

/* PATCH 3: comparator configuration follows the bisection switches in Motors.h */
#if BEMF_COMP_HIGHSPEED
  #define COMP2_PWRMODE_BITS  0u                    /* 00 = high speed */
#else
  #define COMP2_PWRMODE_BITS  COMP_CSR_PWRMODE_0    /* 01 = medium speed (original) */
#endif
#if BEMF_COMP_HYST_MEDIUM
  #define COMP2_HYST_BITS     COMP_CSR_HYST_1       /* medium */
#else
  #define COMP2_HYST_BITS     COMP_CSR_HYST_0       /* low (original) */
#endif

//This commutation table defines the 6 steps that are gone through for motor control
//One phase is high, another low, and the third is floating
//the BEMF common is compared with the floating phase
const s_CommutationStep COMMUTATION_TABLE[6] = {

		{e_Phase_HIGH, e_Phase_LOW, e_Phase_FLOAT, e_FLOAT_C, COMP2_SEL_CCOMP, 1},
		{e_Phase_HIGH, e_Phase_FLOAT, e_Phase_LOW, e_FLOAT_B, COMP2_SEL_BCOMP, 0},
		{e_Phase_FLOAT, e_Phase_HIGH, e_Phase_LOW, e_FLOAT_A, COMP2_SEL_ACOMP, 1},
		{e_Phase_LOW, e_Phase_HIGH, e_Phase_FLOAT, e_FLOAT_C, COMP2_SEL_CCOMP, 0},
		{e_Phase_LOW, e_Phase_FLOAT, e_Phase_HIGH, e_FLOAT_B, COMP2_SEL_BCOMP, 1},
		{e_Phase_FLOAT, e_Phase_LOW, e_Phase_HIGH, e_FLOAT_A, COMP2_SEL_ACOMP, 0},

};

//////////////////////////////////////////////////////////////
/// Function: Motors_phase_A_set
///
/// Description: Drive the phase to a specific state based on the current
///              mode it is in
///              High: Low side of the PWM is forced off
///				 Low: High side of the PWM is forced off
///				 Float: both the high and low sides are forced off
///
/// Inputs: e_PhaseMode mode, uint16_t duty
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
static inline void Motors_phase_A_set(e_PhaseMode mode, uint16_t duty)
{
	switch(mode){
		case e_Phase_HIGH:
		{
			TIM1->CCR3 = duty;
//			TIM1->CCER |= TIM_CCER_CC3E;
//			TIM1->CCER &= ~TIM_CCER_CC3NE;
			TIM1->CCER |= (TIM_CCER_CC3E | TIM_CCER_CC3NE);
			break;
		}
		case e_Phase_LOW:
		{
			TIM1->CCR3 = PWM_ARR + 1U;
			TIM1->CCER &= ~TIM_CCER_CC3E;
			TIM1->CCER |= TIM_CCER_CC3NE;
			break;
		}
		case e_Phase_FLOAT:
		{
			TIM1->CCR3 = 0u;
			TIM1->CCER &= ~(TIM_CCER_CC3E | TIM_CCER_CC3NE);
			break;
		}
	}
}


//////////////////////////////////////////////////////////////
/// Function: Motors_phase_B_set
///
/// Description: Drive the phase to a specific state based on the current
///              mode it is in
///              High: Low side of the PWM is forced off
///				 Low: High side of the PWM is forced off
///				 Float: both the high and low sides are forced off
///
/// Inputs: e_PhaseMode mode, uint16_t duty
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
static inline void Motors_phase_B_set(e_PhaseMode mode, uint16_t duty)
{
	switch(mode){
		case e_Phase_HIGH:
		{
			TIM1->CCR2 = duty;
//			TIM1->CCER |= TIM_CCER_CC2E;
//			TIM1->CCER &= ~TIM_CCER_CC2NE;
			TIM1->CCER |= (TIM_CCER_CC2E | TIM_CCER_CC2NE);
			break;
		}
		case e_Phase_LOW:
		{
			TIM1->CCR2 = PWM_ARR + 1U;
			TIM1->CCER &= ~TIM_CCER_CC2E;
			TIM1->CCER |= TIM_CCER_CC2NE;
			break;
		}
		case e_Phase_FLOAT:
		{
			TIM1->CCR2 = 0u;
			TIM1->CCER &= ~(TIM_CCER_CC2E | TIM_CCER_CC2NE);
			break;
		}
	}
}


//////////////////////////////////////////////////////////////
/// Function: Motors_phase_C_set
///
/// Description: Drive the phase to a specific state based on the current
///              mode it is in
///              High: Low side of the PWM is forced off
///				 Low: High side of the PWM is forced off
///				 Float: both the high and low sides are forced off
///
/// Inputs: e_PhaseMode mode, uint16_t duty
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
static inline void Motors_phase_C_set(e_PhaseMode mode, uint16_t duty)
{
	switch(mode){
		case e_Phase_HIGH:
		{
			TIM1->CCR1 = duty;
//			TIM1->CCER |= TIM_CCER_CC1E;
//			TIM1->CCER &= ~TIM_CCER_CC1NE;
			TIM1->CCER |= (TIM_CCER_CC1E | TIM_CCER_CC1NE);
			break;
		}
		case e_Phase_LOW:
		{
			TIM1->CCR1 = PWM_ARR + 1U;
			TIM1->CCER &= ~TIM_CCER_CC1E;
			TIM1->CCER |= TIM_CCER_CC1NE;
			break;
		}
		case e_Phase_FLOAT:
		{
			TIM1->CCR1 = 0u;
			TIM1->CCER &= ~(TIM_CCER_CC1E | TIM_CCER_CC1NE);
			break;
		}
	}
}


//////////////////////////////////////////////////////////////
/// Function: Motors_commutation_step
///
/// Description: Move to the next commutation step for each of the phases
///
/// Inputs: uint8_t step, uint16_t duty
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
void Motors_commutation_step(uint8_t step, uint16_t duty)
{
	uint32_t prim = __get_PRIMASK();
	__disable_irq();

	const s_CommutationStep *s = &COMMUTATION_TABLE[step];

	/* Release the outgoing phase before engaging the incoming one, so two
	   phases are never driven high at once during the transition. */
	if (s->a == e_Phase_FLOAT) { Motors_phase_A_set(e_Phase_FLOAT, duty); }
	if (s->b == e_Phase_FLOAT) { Motors_phase_B_set(e_Phase_FLOAT, duty); }
	if (s->c == e_Phase_FLOAT) { Motors_phase_C_set(e_Phase_FLOAT, duty); }

	/* A phase whose role is unchanged gets the same register values written
	   back, which is a no-op, so it keeps conducting without interruption. */
	Motors_phase_A_set(s->a, duty);
	Motors_phase_B_set(s->b, duty);
	Motors_phase_C_set(s->c, duty);

	TIM1->CCR5 = duty;

	__set_PRIMASK(prim);
}
//void Motors_commutation_step(uint8_t step, uint16_t duty)
//{
//	__disable_irq();
//
//	//create dead time by turning everything off
//	TIM1->CCER &= ~(TIM_CCER_CC1E | TIM_CCER_CC1NE
//					| TIM_CCER_CC2E | TIM_CCER_CC2NE
//					| TIM_CCER_CC3E | TIM_CCER_CC3NE);
//
//	TIM1->CCR1 = 0u;
//	TIM1->CCR2 = 0u;
//	TIM1->CCR3 = 0u;
//
//	//Move to the next stage of each of the phases using the commutation table
//	const s_CommutationStep *s = &COMMUTATION_TABLE[step];
//	Motors_phase_A_set(s->a, duty);
//	Motors_phase_B_set(s->b, duty);
//	Motors_phase_C_set(s->c, duty);
//
//	TIM1->CCR5 = duty;   /* blanking threshold tracks the drive duty */
//	TIM1->EGR = TIM_EGR_COMG;
//
//	__enable_irq();
//
//}


//////////////////////////////////////////////////////////////
/// Function: Motors_commutate
///
/// Description: Begin the commutation
///
/// Inputs:
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
void Motors_commutate(void)
{
	//increment the step counter and keep it in bounds
	g_step = STEP_NEXT(g_step);   /* PATCH 5: was (g_step + 1u) % 6u */

	//move to the next step
	Motors_commutation_step(g_step, g_pwm_duty);
}


//////////////////////////////////////////////////////////////
/// Function: Motors_throttle_to_duty
///
/// Description: convert the received throttle into a usable duty cycle
///
/// Inputs: uint16_t throttle
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
uint16_t Motors_throttle_to_duty(uint16_t throttle)
{

//	//if its a special command throttle dont turn the motors
//	if (throttle < 48u)
//	{
//		return 0u;
//	}
//
//	//if the throttle is greater than max cap it
//	if (throttle > 2047u)
//	{
//		throttle = 2047u;
//	}
//
//	//convert based on the PWM setup of the timers
//	return (uint16_t)(((uint32_t)(throttle - 48U) * PWM_ARR) / (2047U - 48U));

	uint32_t duty = ((uint32_t)(throttle - 48U) * PWM_ARR) / (2047U - 48U);
	if (duty > MAX_DUTY) { duty = MAX_DUTY; }
	return (uint16_t)duty;
}


//#define COMP2_SEL_ACOMP 0b0111 //pin PB7
//#define COMP2_SEL_BCOMP 0b0110 //pin PB3
//#define COMP2_SEL_CCOMP 0b1000 //pin PA2
//#define COMP2_SEL_BEMFREF 0b10 //pin PA3
void Motors_comparator2_init(void)
{
	/* PATCH 3: power mode and hysteresis come from the bisection switches.
	 * Note COMP_CSR_PWRMODE_0 is MEDIUM speed (HAL: COMP_POWERMODE_MEDIUMSPEED
	 * == COMP_CSR_PWRMODE_0); high speed is 00. */
	/* PATCH 4: mask the comparator interrupt BEFORE enabling the comparator.
	 * MX_COMP2_Init() (TriggerMode IT_RISING) leaves EXTI line 18 unmasked
	 * and the NVIC line enabled at priority 0. The old order enabled the
	 * comparator first, so a rising edge at power-up fired the ISR right
	 * here, during boot, before TIM1 or TIM16 were running. */
	NVIC_DisableIRQ(ADC1_COMP_IRQn);
	EXTI->IMR1  &= ~(1UL << 18);

	COMP2->CSR = (COMP2_SEL_BEMFREF << COMP_CSR_INPSEL_Pos)
	           | (COMP2_SEL_CCOMP   << COMP_CSR_INMSEL_Pos)
	           | COMP2_HYST_BITS
	           | COMP2_PWRMODE_BITS
	           | COMP_CSR_EN;

	/* polarity is normalised per step in set_phase(), so the output is 1
	   after the crossing and only the rising edge is ever wanted */
	EXTI->RTSR1 |=  (1UL << 18);
	EXTI->FTSR1 &= ~(1UL << 18);

	/* drop anything the enable latched; Motors_comparator2_arm() re-enables */
	EXTI->RPR1 = (1UL << 18);
	EXTI->FPR1 = (1UL << 18);
	NVIC_ClearPendingIRQ(ADC1_COMP_IRQn);
}

void Motors_comparator2_set_phase(uint8_t step)
{
	const s_CommutationStep *s = &COMMUTATION_TABLE[step];

#if BEMF_COMP_NO_RESTART
	/* one register write with EN left set: no comparator restart */
	uint32_t csr = COMP2->CSR & ~(COMP_CSR_INMSEL_Msk | COMP_CSR_POLARITY);
	csr |= (s->CompSel << COMP_CSR_INMSEL_Pos)
	     | (s->ZeroCrossingRising ? 0U : COMP_CSR_POLARITY)
	     | COMP_CSR_EN;
	COMP2->CSR = csr;
#else
	/* original: EN cleared and set again every commutation */
	COMP2->CSR &= ~COMP_CSR_EN;
	COMP2->CSR &= ~(COMP_CSR_INMSEL_Msk | COMP_CSR_POLARITY);
	COMP2->CSR |= (s->CompSel << COMP_CSR_INMSEL_Pos)
	           | (s->ZeroCrossingRising ? 0U : COMP_CSR_POLARITY)
	           | COMP_CSR_EN;
#endif

	/* EXTI edge selection is done once in Motors_comparator2_init()
	 * (rising only; polarity is normalised per step above) */

//	COMP2->CSR &= ~COMP_CSR_EN;
//	COMP2->CSR &= ~COMP_CSR_INMSEL_Msk;
//	COMP2->CSR |= (s->CompSel << COMP_CSR_INMSEL_Pos) | COMP_CSR_EN;
//
//	if(s->ZeroCrossingRising)
//	{
//		EXTI->RTSR1 |= (1UL << 18);
//		EXTI->FTSR1 &= ~(1UL << 18);
//	}
//	else
//	{
//		EXTI->FTSR1 |= (1UL << 18);
//		EXTI->RTSR1 &= ~(1UL << 18);
//	}



//	COMP2->CSR &= ~COMP_CSR_EN;
//	COMP2->CSR &= ~(COMP_CSR_INMSEL_Msk | COMP_CSR_POLARITY);
//	COMP2->CSR |= (s->CompSel << COMP_CSR_INMSEL_Pos)
//			   | (s->ZeroCrossingRising ? COMP_CSR_POLARITY : 0U)
//			   | COMP_CSR_EN;

//	uint32_t t = micros();
//	while ((micros() - t) < 200U) { __NOP(); }

}

void Motors_comparator2_arm(void)
{
	EXTI->RPR1 = (1ul << 18);
	EXTI->FPR1  = (1UL << 18);
	EXTI->IMR1 |= (1ul << 18);
	NVIC_EnableIRQ(ADC1_COMP_IRQn);

}

void Motors_comparator2_disarm(void)
{
	NVIC_DisableIRQ(ADC1_COMP_IRQn);
	EXTI->IMR1 &= ~(1ul << 18);
	EXTI->RPR1 = (1ul << 18);
	EXTI->FPR1 = (1ul << 18);   /* ===== FIX 3: was only clearing RPR1 ===== */

}


void Motors_tim14_start(uint32_t delay_us)
{

	   uint32_t prim = __get_PRIMASK();
	    __disable_irq();
	    start_count++;
	    TIM14->CR1 &= ~TIM_CR1_CEN;
	    TIM14->ARR  = (delay_us > 1u) ? (delay_us - 1u) : 1u;
	    TIM14->EGR  = TIM_EGR_UG;
	    TIM14->SR   = 0u;
	    NVIC_ClearPendingIRQ(TIM14_IRQn);
	    TIM14->CR1 |= TIM_CR1_CEN;
	    __set_PRIMASK(prim);
//	start_count++;
//
//	TIM14->CR1 &= ~TIM_CR1_CEN;
//	TIM14->ARR = (delay_us > 0u) ? (delay_us - 1u) : 0u;
//	TIM14->EGR = TIM_EGR_UG;
//	TIM14->SR = 0u;
//	TIM14->CR1 |= TIM_CR1_CEN;
}

/* CHANGE: Motors_comp_level() moved to Motors.h as static inline */

/* ===== FIX 3: level the comparator should hold AFTER a valid crossing =====
 *
 * INP = BEMF_Common, INM = floating phase, so output is 1 when the phase sits
 * below neutral. ZeroCrossingRising == 1 means we trigger on the rising
 * comparator edge, therefore the post-crossing level is 1. Same value either
 * way, so the table field doubles as the expected level.
 */
uint8_t Motors_comp_expected(uint8_t step)
{
	(void)step;
		return 1u;
   // return COMMUTATION_TABLE[step].ZeroCrossingRising ? 1u : 0u;
}

/* ===== FIX 2: blanking scales with speed instead of a fixed 30us ===== */
uint32_t Motors_blank_us(void)
{
    /* CHANGE: based on the step period (15 electrical deg), not on
     * g_comm_delay_us, which now shrinks with timing advance. This value
     * is also used as the ZC time gate in the comparator ISR. */
    uint32_t blank = g_period_filt / 8u; //4u;

    if (blank < BEMF_BLANK_MIN_US) { blank = BEMF_BLANK_MIN_US; }
    if (blank > BEMF_BLANK_MAX_US) { blank = BEMF_BLANK_MAX_US; }

    return blank;
}

/* ===== FIX 3: filter depth follows speed, AM32 maps 500us..100us to 12..3 ===== */
void Motors_update_filter_level(void)
{
    uint32_t ci = g_period_filt;   /* full commutation interval */

    if ((zc_count < 100u) || (ci > 500u))
    {
        g_filter_level = FILTER_LEVEL_START;
    }
    else if (ci < 100u)
    {
        g_filter_level = FILTER_LEVEL_MIN;
    }
    else
    {
        g_filter_level = (uint8_t)(FILTER_LEVEL_MIN
                        + (((ci - 100u) * (FILTER_LEVEL_START - FILTER_LEVEL_MIN)) / 400u));
    }
}

/* ===== FIX 4: clear the estimator on every state change ===== */
void Motors_bemf_reset(void)
{
	g_period_filt   = 0u;
	g_period_prev   = 0u;
	g_filter_level  = FILTER_LEVEL_START;
	g_zc_rejected   = 0u;
	zc_count        = 0u;
	g_comm_delay_us = 0u;
	g_period_valid  = 1u;
	g_dbg_off_min = 0xFFFFFFFFu;
	g_dbg_off_max = 0u;
	g_miss_run = 0u;
}

void Motors_coast(void)
{
	Motors_comparator2_disarm();

	TIM14->CR1 &= ~TIM_CR1_CEN;
	TIM14->SR   = 0u;
	NVIC_ClearPendingIRQ(TIM14_IRQn);

	TIM1->CCR1 = 0u;
	TIM1->CCR2 = 0u;
	TIM1->CCR3 = 0u;
	TIM1->CCR5 = 0u;
	TIM1->CCER &= ~(TIM_CCER_CC1E | TIM_CCER_CC1NE
	              | TIM_CCER_CC2E | TIM_CCER_CC2NE
	              | TIM_CCER_CC3E | TIM_CCER_CC3NE);
	TIM1->EGR = TIM_EGR_COMG;

	g_tim14_purpose = e_TIM14_COMMUTATE;
	g_demag_waiting = 0u;                     /* PATCH 3 */
}

//////////////////////////////////////////////////////////////
/// Function: Motors_zc_timeout_us
///
/// Description: How long to wait for a crossing after arming. We give up
///              1.25 steps after commutation (the crossing is expected
///              ~0.75 step after it). PATCH: arming no longer always
///              happens exactly blank_us after commutation (demag-aware
///              arming can push it later), so the caller passes the actual
///              commutation->arm time and gets the remainder.
///////////////////////////////////////////////////////////////
uint32_t Motors_zc_timeout_us(uint32_t since_comm_us)
{
	uint32_t total = g_period_filt + (g_period_filt >> 2);

	if (total <= (since_comm_us + ZC_TIMEOUT_MIN_US))
	{
		return ZC_TIMEOUT_MIN_US;
	}
	return total - since_comm_us;
}

//////////////////////////////////////////////////////////////
/// Function: Motors_do_commutate
///
/// Description: Advance one step and schedule the end of blanking.
///              Shared by the normal path and the missed-crossing path.
///////////////////////////////////////////////////////////////
void Motors_do_commutate(void)
{
	g_demag_waiting = 0u;                     /* PATCH 3 */
	g_step = STEP_NEXT(g_step);   /* PATCH 5: was (g_step + 1u) % 6u */
	Motors_commutation_step(g_step, g_pwm_duty);
	Motors_comparator2_set_phase(g_step);

	g_last_comm_us  = micros();
	g_tim14_purpose = e_TIM14_BLANK_DONE;
	Motors_tim14_start(Motors_blank_us());
}

/* CHANGE: Motors_pwm_window() moved to Motors.h as static inline */

//////////////////////////////////////////////////////////////
/// Function: Motors_comp_sample
///
/// Description: One comparator reading guaranteed to be taken inside the
///              PWM on time. Spins until the window opens rather than
///              giving up, so a caller gets a valid sample per call instead
///              of a 1-in-10 chance. Returns 2 if no window appeared.
///////////////////////////////////////////////////////////////
uint8_t Motors_comp_sample(void)
{
	uint16_t guard = 0u;

	while (!Motors_pwm_window())
	{
		if (++guard > ZC_SAMPLE_GUARD)
		{
			return 2u;
		}
	}
	return Motors_comp_level();
}
