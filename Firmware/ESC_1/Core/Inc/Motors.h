///////////////////////////////////////
// Motors definitions
//
//
//
// Initial Design by PZ 7/11/26
////////////////////////////////////////
#ifndef MOTORS_H_
#define MOTORS_H_

//includes//////////////
#include <stdint.h>


//Defines///////////////
#define SYSCLK_HZ               64000000UL
#define PWM_FREQ_HZ             20000UL
#define PWM_ARR                 ((SYSCLK_HZ / PWM_FREQ_HZ) - 1U)  // 3199

#define ALIGN_DUTY_PCT          10U
#define ALIGN_DUTY              ((PWM_ARR * ALIGN_DUTY_PCT) / 100U)
#define ALIGN_HOLD_MS           200U

#define OPEN_LOOP_START_US      8000U
#define OPEN_LOOP_MIN_US        1500U
#define OPEN_LOOP_RAMP_US       50U
#define STALL_TIMEOUT_MULT      10U



//Structs///////////////

//enums/////////////////

//enum to define the different sates of the motor
typedef enum {

	e_MotorIDLE, //throttle sits at 0
	e_MotorALIGN, //aligning the motor
	e_MotorOPENLOOP, //no position sensing when the motor runs
	e_MotorCLOSEDLOOP //using Back EMF

}e_MotorState;

//enum to define which phase needs to be undriven
typedef enum {
	e_FLOAT_A = 0u,
	e_FLOAT_B = 1u,
	e_FLOAT_C = 2u,
} e_FloatingPhase;


//enum to define how the phase is being drive
typedef enum {
	e_Phase_HIGH,
	e_Phase_LOW,
	e_Phase_FLOAT,
} e_PhaseMode;


//Struct to define the needed parameters during a commutation step
typedef struct {
	e_PhaseMode a;
	e_PhaseMode b;
	e_PhaseMode c;

	e_FloatingPhase floatPhase;

	uint32_t CompSel; //select to choose which phase to compare with BEMF common

	uint8_t ZeroCrossingRising; // 1 = zero crossing is rising on the floating phase
} s_CommutationStep;

//Variables/////////////
extern volatile uint8_t   g_step;
extern volatile uint16_t  g_pwm_duty;
extern volatile uint32_t  g_last_zc_us;
extern volatile uint32_t  g_comm_delay_us;
extern volatile uint16_t  g_throttle;
extern volatile e_MotorState  g_esc_state;
extern volatile uint32_t g_ms;


//prototypes///////////////
static inline void Motors_phase_A_set(e_PhaseMode mode, uint16_t duty);
static inline void Motors_phase_B_set(e_PhaseMode mode, uint16_t duty);
static inline void Motors_phase_C_set(e_PhaseMode mode, uint16_t duty);

void Motors_commutation_step(uint8_t step, uint16_t duty);
void Motors_commutate(void);
uint16_t Motors_throttle_to_duty(uint16_t throttle);

void Motors_comparator2_init(void);
void Motors_comparator2_set_phase(uint8_t step);
void Motors_comparator2_arm(void);
void Motors_comparator2_disarm(void);

void Motors_tim14_start(uint32_t delay_us);

#endif /* MOTORS_H_ */
