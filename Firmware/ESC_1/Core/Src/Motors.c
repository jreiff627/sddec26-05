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
	g_step = (g_step + 1u) % 6u;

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
	COMP2->CSR = (COMP2_SEL_BEMFREF << COMP_CSR_INPSEL_Pos)
	           | (COMP2_SEL_CCOMP   << COMP_CSR_INMSEL_Pos)
	//           | COMP_BLANKINGSRC_TIM1_OC5
			   | COMP_CSR_HYST_0
	           | COMP_CSR_PWRMODE_0
	           | COMP_CSR_EN;

	    EXTI->RTSR1 |= (1UL << 18);
	    EXTI->FTSR1 |= (1UL << 18);
	    EXTI->IMR1  &= ~(1UL << 18);
}

void Motors_comparator2_set_phase(uint8_t step)
{
	const s_CommutationStep *s = &COMMUTATION_TABLE[step];


//	COMP2->CSR &= ~COMP_CSR_EN;
//	COMP2->CSR &= ~COMP_CSR_INMSEL_Msk;          // polarity left alone (stays non-inverted)
//	COMP2->CSR |= (s->CompSel << COMP_CSR_INMSEL_Pos) | COMP_CSR_EN;


//	void Motors_comparator2_set_phase(uint8_t step)
//	{
//		const s_CommutationStep *s = &COMMUTATION_TABLE[step];

		COMP2->CSR &= ~COMP_CSR_EN;
		COMP2->CSR &= ~(COMP_CSR_INMSEL_Msk | COMP_CSR_POLARITY);
		COMP2->CSR |= (s->CompSel << COMP_CSR_INMSEL_Pos)
		           | (s->ZeroCrossingRising ? 0U : COMP_CSR_POLARITY)
		           | COMP_CSR_EN;

		/* polarity now normalises every step, so the output is 1 after the
		   crossing and the edge is always rising */
		EXTI->RTSR1 |=  (1UL << 18);
		EXTI->FTSR1 &= ~(1UL << 18);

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
}

//////////////////////////////////////////////////////////////
/// Function: Motors_zc_timeout_us
///
/// Description: How long to wait for a crossing after arming. The next
///              commutation is due 2*comm_delay after the last one, and
///              arming happens blank_us into that, so the remainder is
///              exactly when we should give up and commutate anyway.
///////////////////////////////////////////////////////////////
uint32_t Motors_zc_timeout_us(void)
{
	/* CHANGE: give up one full step period after commutation. The old
	 * 2 * g_comm_delay_us would now fire before the crossing even arrives,
	 * because the crossing is expected (30 + advance) deg after commutation. */
	uint32_t blank = Motors_blank_us();
	//uint32_t total = g_period_filt;
	uint32_t total = g_period_filt + (g_period_filt >> 2);

	if (total <= (blank + 20u))
	{
		return 20u;
	}
	return total - blank;
}

//////////////////////////////////////////////////////////////
/// Function: Motors_do_commutate
///
/// Description: Advance one step and schedule the end of blanking.
///              Shared by the normal path and the missed-crossing path.
///////////////////////////////////////////////////////////////
void Motors_do_commutate(void)
{
	g_step = (g_step + 1u) % 6u;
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
