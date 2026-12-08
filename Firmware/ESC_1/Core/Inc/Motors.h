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
#include "stm32g0xx.h"


//Defines///////////////
#define SYSCLK_HZ               64000000UL

#define PWM_FREQ_HZ             20000UL
#define PWM_ARR                 ((SYSCLK_HZ / PWM_FREQ_HZ) - 1U)  // 3199
#define PWM_PERIOD_US           (1000000UL / PWM_FREQ_HZ)         // 50

#define ALIGN_DUTY_PCT          8u //20u //10U
#define ALIGN_DUTY              ((PWM_ARR * ALIGN_DUTY_PCT) / 100U)
#define ALIGN_HOLD_MS           300u //200U

#define OPEN_LOOP_START_US      5000u //2000u //8000U
#define OPEN_LOOP_MIN_US        600u //700u //400u //1500U
#define OPEN_LOOP_RAMP_US       10u //20u //50U
#define STALL_TIMEOUT_MULT      20u //8u //10U
#define BEMF_BLANK_US           30u//60u

#define OPEN_LOOP_DUTY          ALIGN_DUTY
#define DUTY_RAMP_STEP          2u           // counts per ms, ~75 ms from 8% to 12.6%

#define MAX_DUTY ((PWM_ARR * 95u) / 100u)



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

typedef enum {
    e_TIM14_COMMUTATE = 0u,
    e_TIM14_BLANK_DONE,
	e_TIM14_ZC_TIMEOUT
} e_Tim14Purpose;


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
extern volatile uint16_t  g_test_throttle;
extern volatile e_MotorState  g_esc_state;
extern volatile uint32_t g_ms;
extern volatile uint32_t zc_count;
extern volatile uint32_t tim14_count;
extern volatile uint32_t start_count;
extern const s_CommutationStep COMMUTATION_TABLE[6];
extern volatile e_Tim14Purpose g_tim14_purpose;
extern volatile uint32_t g_tim16_overflow;
extern volatile uint32_t g_stall_step;

extern volatile uint32_t g_last_comm_us;   // timestamp of last commutation, gate reference
extern volatile uint32_t g_period_filt;    // IIR-filtered commutation interval, us
extern volatile uint32_t g_period_prev;    // previous raw interval, us
extern volatile uint8_t  g_filter_level;   // consecutive comparator samples required
extern volatile uint32_t g_zc_rejected;    // debug: crossings thrown away
extern volatile uint32_t g_dbg_zc_total;   // every accepted crossing, ever
extern volatile uint32_t g_dbg_handoffs;   // open loop -> closed loop
extern volatile uint32_t g_dbg_stalls;     // closed-loop stall detections
extern volatile uint32_t g_dbg_giveups;    // open-loop give-ups
extern volatile uint8_t  g_dbg_best_zc;    // high-water mark of ol_good_zc
extern volatile uint8_t g_period_valid;
extern volatile uint32_t g_dbg_zc_offset;
extern volatile uint32_t g_dbg_off_min;
extern volatile uint32_t g_dbg_off_max;
extern volatile uint32_t g_dbg_zc_at_arm;  //ZCs accepted in the first PWM period after arming (suspect)
extern volatile uint32_t g_dbg_pre_crossed; //still crossed at half a step (rotor ahead)
extern volatile uint32_t g_dbg_demag_ext;  // blank-end re-checks because the phase still read "crossed"
extern volatile uint32_t g_dbg_arm_max_us; //longest commutation->arm time. Zero it by hand.
extern volatile uint32_t g_arm_offset_us;  // commutation->arm time for the current step
extern volatile uint32_t g_dbg_confirm_us_max; // longest confirm loop on an ACCEPTED crossing, us. Zero it by hand.
extern volatile uint32_t g_dbg_demag_max_us;   //longest real demag seen (DEMAG_WAIT=1, re-check that CLEARED). Zero by hand.
extern volatile uint8_t  g_demag_waiting;      //internal, set while TIM14 is re-checking for demag
extern volatile uint32_t g_dbg_isr_us_comp;    //cumulative us in comparator ISR
extern volatile uint32_t g_dbg_isr_us_tim14;   // cumulative us in TIM14 ISR
extern volatile uint32_t g_dbg_isr_load_pct;   // % of CPU in those two ISRs, last ~100 ms
extern volatile uint32_t g_dbg_isr_load_max;   // highest load seen while in CLOSED LOOP. Zero by hand.

#define BEMF_BLANK_DIV          2u     // blank = g_comm_delay_us / 2
#define BEMF_BLANK_MIN_US       15u //80u

#define ZC_GATE_DIV             2u     // reject ZC sooner than comm_delay/2 after commutation
#define FILTER_LEVEL_START      12u   // AM32 uses 12 while zero_crosses < 100
#define FILTER_LEVEL_MIN        3u

#define ZC_MAX_PERIOD_MULT      2u    //clamp filter input to 2x the estimate
#define ZC_TIMEOUT_MULT         2u    //commutate anyway at 2x comm_delay after commutation
#define ZC_MAX_MISSES           8u    // consecutive misses before giving up


#define BEMF_COMP_HIGHSPEED     0   // 1: COMP2 high-speed       0: medium speed (original PWRMODE_0)
#define BEMF_COMP_HYST_MEDIUM   0   // 1: medium hysteresis       0: low (original HYST_0)
#define BEMF_COMP_NO_RESTART    0   // 1: switch input with EN held   0: clear/set EN every commutation (original)
#define BEMF_CONFIRM_UPDOWN     0   // 1: up/down confirm count   0: reject on first bad sample (original)
#define BEMF_DEMAG_WAIT         0   // 1: short demag wait, then original pre-crossed path   0: original pre-crossed path
#define BEMF_FORCE_INLINE       0   // 1: always_inline sampling helpers  0: plain static inline (original; at -O0
                                    //   these are real calls, which also spaces the confirm samples further apart)
#define BEMF_PRECROSS_NO_CUT    1   // 1: pre-crossed accepts the crossing but leaves the period estimate to real
                                    //   measurements   0: also cut the estimate by 1/16 (original).


#define ZC_SAMPLE_GUARD         800u   // bounded spin: open-loop Motors_comp_sample(), and the ISR confirm-loop backstop
#define ZC_MIN_DELAY_US         20u


#define ZC_CONFIRM_BASE_US        10u
#define ZC_CONFIRM_US_PER_SAMPLE  6u

#define DEMAG_RECHECK_US        4u
#define DEMAG_MAX_US            25u
#define ZC_TIMEOUT_MIN_US       20u

#define ZC_MIN_PERIOD_DIV       4u     // reject periods under filtered/4

#define OPEN_LOOP_VALIDATE_US   1000u  // start checking BEMF once step period drops below this
#define OL_BEMF_CONFIRM         3u     // consecutive polls to call a crossing seen
#define OL_GOOD_ZC_REQUIRED     6u     // consecutive steps with a seen crossing
#define OL_SETTLE_STEPS         12u    // commutations at min period before handoff


#define OL_GIVEUP_STEPS       300u   // commutations at min period with no handoff
#define OL_GIVEUP_MS          3000u  // hard ceiling on one open-loop attempt
#define OL_RETRY_COOLDOWN_MS  500u   // coast time before retrying
#define OL_MAX_ATTEMPTS       5u     // consecutive failures before staying idle

#define STALL_MIN_US          2000u
#define BEMF_BLANK_MAX_US       400u   // absolute cap on the blanking window

#define ZC_ADVANCE_DEG          15u   // CHANGE: timing advance, AM32 default is 15 deg

#define ZC_COMM_K_Q16           ((((30u - ZC_ADVANCE_DEG) * 65536u) + 30u) / 60u)
#define ZC_COMM_DELAY(step_us)  ((uint32_t)(((uint32_t)(step_us) * ZC_COMM_K_Q16) >> 16))

#define STEP_NEXT(s)            ((uint8_t)(((s) >= 5u) ? 0u : ((s) + 1u)))

#define ZC_MIN_PERIOD_US        30u

#define MIN_RUN_DUTY        OPEN_LOOP_DUTY  // duty at throttle 48; tune down later
#define HANDOFF_HOLD_ZC     100u            // crossings before duty may drop below OPEN_LOOP_DUTY
#define DUTY_FILT_SHIFT     3u              // close 1/8 of the remaining gap per ms
#define DUTY_SLEW_K         2400u           // max counts/ms = K / step period
#define DUTY_SLEW_MAX       48u
#define MOTOR_KV            1860u
#define MOTOR_POLE_PAIRS    7u
// (duty counts x step period us) that just cancels BEMF, times Vbat in mV
#define DUTY_BEMF_NUM       ((uint32_t)((60000000ULL * 1000ULL * PWM_ARR) / (6ULL * MOTOR_POLE_PAIRS * MOTOR_KV)))
#define DUTY_BEMF_K         (DUTY_BEMF_NUM / 14000u)   // fallback when there's no valid voltage reading
#define DUTY_HEADROOM       250u

#define VBUS_MIN_MV         6000u     // readings below this are treated as invalid
#define VBUS_MAX_MV         17000u    // 4S full (16.8 V) + ADC margin; also the fallback

//prototypes///////////////


extern volatile uint32_t g_dbg_missed;   // total missed crossings
extern volatile uint32_t g_miss_run;     //consecutive misses right now

uint32_t Motors_zc_timeout_us(uint32_t since_comm_us);
void     Motors_do_commutate(void);

void Motors_commutation_step(uint8_t step, uint16_t duty);
void Motors_commutate(void);
uint16_t Motors_throttle_to_duty(uint16_t throttle);

void Motors_comparator2_init(void);
void Motors_comparator2_set_phase(uint8_t step);
void Motors_comparator2_arm(void);
void Motors_comparator2_disarm(void);

void Motors_tim14_start(uint32_t delay_us);

uint8_t  Motors_comp_expected(uint8_t step);
uint32_t Motors_blank_us(void);
void     Motors_update_filter_level(void);
void     Motors_bemf_reset(void);
void Motors_coast(void);
uint8_t  Motors_comp_sample(void);


#if BEMF_FORCE_INLINE
  #define BEMF_INLINE_ATTR  __attribute__((always_inline))
#else
  #define BEMF_INLINE_ATTR
#endif


static inline BEMF_INLINE_ATTR uint8_t Motors_comp_level(void)
{
    return (uint8_t)((COMP2->CSR >> 30) & 1u);
}

static inline BEMF_INLINE_ATTR uint8_t Motors_pwm_window(void)
{
    uint32_t cnt  = TIM1->CNT;
    uint32_t duty = TIM1->CCR5;

    if (duty < 16u) { return 0u; }
    return ((cnt > (duty >> 2)) && ((cnt + 16u) < duty)) ? 1u : 0u;
}

static inline BEMF_INLINE_ATTR uint8_t Motors_quiet_window(void)
{
    uint32_t cnt  = TIM1->CNT;
    uint32_t duty = TIM1->CCR5;
    const uint32_t m = 64u;

    if (cnt < m)
    {
    	return 0u;
    }
    if (((cnt + m) > duty) && (cnt < (duty + m)))
    {
    	return 0u;
    }
    if ((cnt + m) > PWM_ARR)
    {
    	return 0u;
    }  /* wrap */
    return 1u;
}


static inline BEMF_INLINE_ATTR uint8_t Motors_comp_read_quiet(void)
{
    for (uint16_t g = 0u; g < 200u; g++)
    {
        if (!Motors_quiet_window()) { continue; }
        uint8_t lvl = Motors_comp_level();
        if (Motors_quiet_window())  { return lvl; }
    }
    return 2u;
}

#endif /* MOTORS_H_ */
