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
#include "stm32g0xx.h"   /* CHANGE: needed for the inline TIM1/COMP2 reads below */


//Defines///////////////
#define SYSCLK_HZ               64000000UL

/* PATCH: PWM_FREQ_HZ is now the single source of truth. tim.c loads PWM_ARR
 * into TIM1 (USER CODE section), so change it here, not in CubeMX.
 * 20 kHz -> ARR 3199, 40 kHz -> 1599, 48 kHz -> 1332.
 * Going to 40-48 kHz is the last step of the fix sequence; at 48 kHz the
 * fixed 500 ns dead time eats a bigger slice of each period, so
 * ALIGN_DUTY_PCT may need a couple more percent for a clean start. */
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

#define OPEN_LOOP_DUTY          ALIGN_DUTY   /* 8%, was max(8%, throttle) */
#define DUTY_RAMP_STEP          2u           /* counts per ms, ~75 ms from 8% to 12.6% */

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
extern volatile e_MotorState  g_esc_state;
extern volatile uint32_t g_ms;
extern volatile uint32_t zc_count;
extern volatile uint32_t tim14_count;
extern volatile uint32_t start_count;
extern const s_CommutationStep COMMUTATION_TABLE[6];
extern volatile e_Tim14Purpose g_tim14_purpose;
extern volatile uint32_t g_tim16_overflow;
extern volatile uint32_t g_stall_step;

extern volatile uint32_t g_last_comm_us;   /* timestamp of last commutation, gate reference */
extern volatile uint32_t g_period_filt;    /* IIR-filtered commutation interval, us */
extern volatile uint32_t g_period_prev;    /* previous raw interval, us */
extern volatile uint8_t  g_filter_level;   /* consecutive comparator samples required */
extern volatile uint32_t g_zc_rejected;    /* debug: crossings thrown away */
extern volatile uint32_t g_dbg_zc_total;   /* every accepted crossing, ever */
extern volatile uint32_t g_dbg_handoffs;   /* open loop -> closed loop */
extern volatile uint32_t g_dbg_stalls;     /* closed-loop stall detections */
extern volatile uint32_t g_dbg_giveups;    /* open-loop give-ups */
extern volatile uint8_t  g_dbg_best_zc;    /* high-water mark of ol_good_zc */
extern volatile uint8_t g_period_valid;
extern volatile uint32_t g_dbg_zc_offset;
extern volatile uint32_t g_dbg_off_min;
extern volatile uint32_t g_dbg_off_max;
extern volatile uint32_t g_dbg_zc_at_arm;  /* CHANGE: ZCs accepted in the first PWM period after arming (suspect) */
extern volatile uint32_t g_dbg_pre_crossed;/* PATCH: moved from stm32g0xx_it.c, still crossed at half a step (rotor ahead) */
extern volatile uint32_t g_dbg_demag_ext;  /* PATCH: blank-end re-checks because the phase still read "crossed" */
extern volatile uint32_t g_dbg_arm_max_us; /* PATCH: longest commutation->arm time. Zero it by hand. */
extern volatile uint32_t g_arm_offset_us;  /* PATCH: commutation->arm time for the current step */
extern volatile uint32_t g_dbg_confirm_us_max; /* PATCH 2/3: longest confirm loop on an ACCEPTED crossing, us. Zero it by hand. */
extern volatile uint32_t g_dbg_demag_max_us;   /* PATCH 3: longest real demag seen (DEMAG_WAIT=1, re-check that CLEARED). Zero by hand. */
extern volatile uint8_t  g_demag_waiting;      /* PATCH 3: internal, set while TIM14 is re-checking for demag */
extern volatile uint32_t g_dbg_isr_us_comp;    /* PATCH 5: cumulative us in comparator ISR */
extern volatile uint32_t g_dbg_isr_us_tim14;   /* PATCH 5: cumulative us in TIM14 ISR */
extern volatile uint32_t g_dbg_isr_load_pct;   /* PATCH 5: % of CPU in those two ISRs, last ~100 ms */
extern volatile uint32_t g_dbg_isr_load_max;   /* PATCH 5: highest load seen while in CLOSED LOOP. Zero by hand. */
/* ===== FIX 2: speed-proportional blanking ===== */
#define BEMF_BLANK_DIV          2u     /* blank = g_comm_delay_us / 2 */
#define BEMF_BLANK_MIN_US       15u //80u    /* floor */

/* ===== FIX 3: zero-cross time gate and sample filter ===== */
#define ZC_GATE_DIV             2u     /* reject ZC sooner than comm_delay/2 after commutation */
#define FILTER_LEVEL_START      12u    /* AM32 uses 12 while zero_crosses < 100 */
#define FILTER_LEVEL_MIN        3u

/* ===== missed-crossing handling ===== */
#define ZC_MAX_PERIOD_MULT      2u    /* clamp filter input to 2x the estimate */
#define ZC_TIMEOUT_MULT         2u    /* commutate anyway at 2x comm_delay after commutation */
#define ZC_MAX_MISSES           8u    /* consecutive misses before giving up */


/* ===== PWM-synchronised BEMF sampling ===== */
/* ===================================================================
 * PATCH 3: BISECTION SWITCHES
 *
 * Rounds 1-2 changed several motor-timing behaviours at once, and the
 * result is worse than your original at 1100. Each change is now a switch:
 *     0 = your ORIGINAL behaviour, 1 = the round-1 change.
 *
 * With every switch at 0 this is your original BEMF/commutation logic plus
 * only the changes that don't alter timing decisions: the scaled confirm
 * budget, always_inline helpers, extra debug counters, the DSHOT decode,
 * the reset-flag clear, and the gate-pin pulldowns (tim.c).
 *
 * Flash all-0 first and confirm it behaves like your original did.
 * Then turn on ONE group at a time and keep only what helps.
 * =================================================================== */
#define BEMF_COMP_HIGHSPEED     0   /* 1: COMP2 high-speed       0: medium speed (original PWRMODE_0) */
#define BEMF_COMP_HYST_MEDIUM   0   /* 1: medium hysteresis       0: low (original HYST_0) */
#define BEMF_COMP_NO_RESTART    0   /* 1: switch input with EN held   0: clear/set EN every commutation (original) */
#define BEMF_CONFIRM_UPDOWN     0   /* 1: up/down confirm count   0: reject on first bad sample (original) */
#define BEMF_DEMAG_WAIT         0   /* 1: short demag wait, then original pre-crossed path   0: original pre-crossed path */
#define BEMF_FORCE_INLINE       0   /* 1: always_inline sampling helpers  0: plain static inline (original; at -O0
                                       these are real calls, which also spaces the confirm samples further apart) */
#define BEMF_PRECROSS_NO_CUT    1   /* 1: pre-crossed accepts the crossing but leaves the period estimate to real
                                       measurements   0: also cut the estimate by 1/16 (original). See PATCH 6
                                       in stm32g0xx_it.c: the unconfirmed cut can ratchet the estimate down to
                                       the 30 us floor, after which the 1.25-step timeout fires before every
                                       real crossing. */

#define ZC_SAMPLE_GUARD         800u   /* bounded spin: open-loop Motors_comp_sample(), and the ISR confirm-loop backstop */
#define ZC_MIN_DELAY_US         20u    /* PATCH 3: back to your 20 for the bisection. Has no effect until the
                                          step is under 80 us (P/4 < 20); 1100 is ~108 us. Revisit for 1400. */

/* PATCH: comparator ISR confirm loop is bounded by time (TIM16, 1 MHz), not
 * iterations, so the bound means the same thing at any PWM frequency.
 *
 * PATCH 2: the budget scales with g_filter_level. Round 1 used a flat 20 us,
 * which cannot hold 12 samples (the level for the first 100 crossings),
 * especially in a -O0 Debug build, so every crossing after handoff timed out
 * and was rejected. budget = BASE + level * PER_SAMPLE:
 *   level 12 (handoff)    -> 82 us   (step is ~600 us there)
 *   level 3  (top speed)  -> 28 us
 * This only bounds a comparator chattering at threshold; a clean crossing
 * leaves as soon as the samples are in. Check g_dbg_confirm_us_max: if it
 * gets close to the budget, raise PER_SAMPLE. */
#define ZC_CONFIRM_BASE_US        10u  /* PATCH 3: was 6 */
#define ZC_CONFIRM_US_PER_SAMPLE  6u   /* PATCH 3: was 4. Generous on purpose: in original (reject-on-first-bad)
                                          mode this should never be the reason a crossing is rejected */

/* PATCH 3 (BEMF_DEMAG_WAIT = 1 only): if the floating phase already reads
 * "crossed" when blanking ends, TIM14 looks again every DEMAG_RECHECK_US for
 * at most min(DEMAG_MAX_US, step/4) after commutation. If it clears, that was
 * demag: arm normally and log the length in g_dbg_demag_max_us. If it is
 * still crossed at the cap, the rotor really is ahead: take your original
 * pre-crossed path (1/16 nudge + immediate accept).
 *
 * Round 1 waited up to HALF A STEP before giving up. At 1100 that turned
 * every rotor-ahead event (~10% of steps in your watch) into a commutation
 * ~22 deg late instead of ~7 deg. That cap was the mistake. */
#define DEMAG_RECHECK_US        4u
#define DEMAG_MAX_US            25u
#define ZC_TIMEOUT_MIN_US       20u

/* ===== FIX 4: interval plausibility ===== */
#define ZC_MIN_PERIOD_DIV       4u     /* reject periods under filtered/4 */

/* ===== FIX 5 + 6: open-loop validation before handoff ===== */
#define OPEN_LOOP_VALIDATE_US   1000u  /* start checking BEMF once step period drops below this */
#define OL_BEMF_CONFIRM         3u     /* consecutive polls to call a crossing seen */
#define OL_GOOD_ZC_REQUIRED     6u     /* consecutive steps with a seen crossing */
#define OL_SETTLE_STEPS         12u    /* commutations at min period before handoff */

/* ===== open-loop give-up ===== */
#define OL_GIVEUP_STEPS       300u   /* commutations at min period with no handoff */
#define OL_GIVEUP_MS          3000u  /* hard ceiling on one open-loop attempt */
#define OL_RETRY_COOLDOWN_MS  500u   /* coast time before retrying */
#define OL_MAX_ATTEMPTS       5u     /* consecutive failures before staying idle */

#define STALL_MIN_US          2000u
#define BEMF_BLANK_MAX_US       400u   /* absolute cap on the blanking window */

#define ZC_ADVANCE_DEG          15u   /* CHANGE: timing advance, AM32 default is 15 deg */

/* PATCH 5: commutation delay = step * (30 - advance) / 60 without a divide.
 * The M0+ has no hardware divider, so "/ 60u" was a library call in the ISR
 * on every crossing, at any optimisation level. Q16 constant instead; for
 * ZC_ADVANCE_DEG = 15 this is exactly step >> 2, bit-identical to before.
 * (Product stays < 2^32 for any step <= 65535 us.) */
#define ZC_COMM_K_Q16           ((((30u - ZC_ADVANCE_DEG) * 65536u) + 30u) / 60u)
#define ZC_COMM_DELAY(step_us)  ((uint32_t)(((uint32_t)(step_us) * ZC_COMM_K_Q16) >> 16))

/* PATCH 5: next step without "% 6u" (another library divide per commutation) */
#define STEP_NEXT(s)            ((uint8_t)(((s) >= 5u) ? 0u : ((s) + 1u)))

#define ZC_MIN_PERIOD_US        30u

//prototypes///////////////
/* PATCH: the static inline Motors_phase_X_set() prototypes were removed from
 * here. They are defined (and only used) in Motors.c, and declaring them in a
 * header made every other file warn "declared static but never defined". */

extern volatile uint32_t g_dbg_missed;   /* total missed crossings */
extern volatile uint32_t g_miss_run;     /* consecutive misses right now */

uint32_t Motors_zc_timeout_us(uint32_t since_comm_us);   /* PATCH: now measured from commutation */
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

/* PATCH 2/3: with BEMF_FORCE_INLINE these are __attribute__((always_inline)).
 * Plain "static inline" is NOT inlined at -O0 (CubeIDE's default Debug
 * build), so in Debug every confirm sample is three real function calls,
 * which is the cost the CHANGE note below was trying to remove. */
#if BEMF_FORCE_INLINE
  #define BEMF_INLINE_ATTR  __attribute__((always_inline))
#else
  #define BEMF_INLINE_ATTR
#endif

/* CHANGE: moved here from Motors.c as static inline. As external functions
 * each confirm sample cost two real calls (~0.5-0.8 us), so the 12-sample
 * filter overran the ~5.5 us on-window and spilled into the next PWM period. */
static inline BEMF_INLINE_ATTR uint8_t Motors_comp_level(void)
{
    return (uint8_t)((COMP2->CSR >> 30) & 1u);   /* COMP2_CSR VALUE */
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
    const uint32_t m = 64u;                                  /* ~1 us around each edge */

    if (cnt < m)                                   { return 0u; }  /* turn-on edge */
    if (((cnt + m) > duty) && (cnt < (duty + m)))  { return 0u; }  /* turn-off edge */
    if ((cnt + m) > PWM_ARR)                       { return 0u; }  /* wrap */
    return 1u;
}

/* PATCH: one comparator reading taken away from PWM edges (the read is
 * discarded if the window closed under it). Returns 2 if no quiet window
 * turned up, which only happens with a broken CCR5. The longest non-quiet
 * stretch is ~2 us, so this normally returns within a few iterations. */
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
