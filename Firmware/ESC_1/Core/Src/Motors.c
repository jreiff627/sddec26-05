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


volatile uint8_t g_step = 0u;
volatile uint16_t g_pwm_duty = 0u;

//This commutation table defines the 6 steps that are gone through for motor control
//One phase is high, another low, and the third is floating
//the BEMF common is compared with the floating phase
static const s_CommutationStep COMMUTATION_TABLE[6] = {

		{e_Phase_HIGH, e_Phase_LOW, e_Phase_FLOAT, e_FLOAT_C, COMP2_SEL_CCOMP, 1},
		{e_Phase_HIGH, e_Phase_FLOAT, e_Phase_LOW, e_FLOAT_B, COMP2_SEL_BCOMP, 1},
		{e_Phase_FLOAT, e_Phase_HIGH, e_Phase_LOW, e_FLOAT_A, COMP2_SEL_ACOMP, 1},
		{e_Phase_LOW, e_Phase_HIGH, e_Phase_FLOAT, e_FLOAT_C, COMP2_SEL_CCOMP, 1},
		{e_Phase_LOW, e_Phase_FLOAT, e_Phase_HIGH, e_FLOAT_B, COMP2_SEL_BCOMP, 1},
		{e_Phase_FLOAT, e_Phase_LOW, e_Phase_HIGH, e_FLOAT_A, COMP2_SEL_ACOMP, 1},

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
			TIM1->CCER |= TIM_CCER_CC3E;
			TIM1->CCER &= ~TIM_CCER_CC3NE;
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
			TIM1->CCER |= TIM_CCER_CC2E;
			TIM1->CCER &= ~TIM_CCER_CC2NE;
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
			TIM1->CCER |= TIM_CCER_CC1E;
			TIM1->CCER &= ~TIM_CCER_CC1NE;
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
	//create dead time by turning everything off
	TIM1->CCER &= ~(TIM_CCER_CC1E | TIM_CCER_CC1NE
					| TIM_CCER_CC2E | TIM_CCER_CC2NE
					| TIM_CCER_CC3E | TIM_CCER_CC3NE);

	TIM1->CCR1 = 0u;
	TIM1->CCR2 = 0u;
	TIM1->CCR3 = 0u;

	//Move to the next stage of each of the phases using the commutation table
	const s_CommutationStep *s = &COMMUTATION_TABLE[step];
	Motors_phase_A_set(s->a, duty);
	Motors_phase_B_set(s->a, duty);
	Motors_phase_C_set(s->a, duty);

	TIM1->EGR = TIM_EGR_COMG;

}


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

	//if its a special command throttle dont turn the motors
	if (throttle < 48u)
	{
		return 0u;
	}

	//if the throttle is greater than max cap it
	if (throttle > 2047u)
	{
		throttle = 2047u;
	}

	//convert based on the PWM setup of the timers
	return (uint16_t)(((uint32_t)(throttle - 48U) * PWM_ARR) / (2047U - 48U));
}
