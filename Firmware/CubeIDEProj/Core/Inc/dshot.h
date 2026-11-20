#ifndef DSHOT_H
#define DSHOT_H

#include <stdbool.h>
#include <stdint.h>
#include <math.h>
#include "main.h"
#include "cmsis_os.h"
#include "logging.h"

extern TIM_HandleTypeDef htim3;


// 120 MHz
#define TIMER_CLOCK												240000000

// The motors all share one timer, timer 3
#define MOTOR_TIM												(&htim3)

// Motor 1 (PC6) - TIM3 Channel 1, DMA1 Stream 0
#define MOTOR_1_TIM_CHANNEL										TIM_CHANNEL_1

// Motor 2 (PC7) - TIM3 Channel 2, DMA1 Stream 1
#define MOTOR_2_TIM_CHANNEL										TIM_CHANNEL_2

// Motor 3 (PC8) - TIM3 Channel 3, DMA1 Stream 2
#define MOTOR_3_TIM_CHANNEL										TIM_CHANNEL_3

// Motor 4 (PB1) - TIM3 Channel 4, DMA1 Stream 3
#define MOTOR_4_TIM_CHANNEL										TIM_CHANNEL_4

//#define KHZ_TO_HZ(x)											((x) * 1000)
//
//#define DSHOT600_HZ												KHZ_TO_HZ(600)
//#define DSHOT300_HZ												KHZ_TO_HZ(300)
//#define DSHOT150_HZ												KHZ_TO_HZ(150)

#define MHZ_TO_HZ(x) 											((x) * 1000000)

#define DSHOT600_HZ     										MHZ_TO_HZ(12)
#define DSHOT300_HZ     										MHZ_TO_HZ(6)
#define DSHOT150_HZ     										MHZ_TO_HZ(3)

#define MOTOR_BIT_0            									8	// CCR value
#define MOTOR_BIT_1            									16	// CCR value
#define MOTOR_BITLENGTH        									20

#define DSHOT_DMA_BUFFER_SIZE   								18 //16 data bits + 2 empty buffer

#define DSHOT_MIN_THROTTLE      								48
#define DSHOT_MAX_THROTTLE     									2047
#define DSHOT_RANGE 											(DSHOT_MAX_THROTTLE - DSHOT_MIN_THROTTLE)

// Special Throttle values
#define DSHOT_CMD_MOTOR_STOP									0
#define DSHOT_CMD_BEEP1											1
#define DSHOT_CMD_BEEP2											2
#define DSHOT_CMD_BEEP3											3

// Wait at least 12ms before sending next command
#define DSHOT_CMD_ESC_INFO										6

// Need to send these 6 times
#define DSHOT_CMD_SPIN_DIRECTION_1								7	// permanently spin in the default direction
#define DSHOT_CMD_SPIN_DIRECTION_2								8	// permanently spin in the reverse direction
#define DSHOT_EXTENDED_TELEMETRY_ENABLE							13
#define DSHOT_EXTENDED_TELEMETRY_DISABLE						14
#define DSHOT_CMD_SPIN_DIRECTION_NORMAL							20	// temporarily spin in the default direction
#define DSHOT_CMD_SPIN_DIRECTION_REVERSED						21	// temporarily spin in the reversed direction

// Test LEDs
#define DSHOT_CMD_LED0_ON										22
#define DSHOT_CMD_LED1_ON										23
#define DSHOT_CMD_LED0_OFF										26
#define DSHOT_CMD_LED1_OFF										27

// Bidirectional telemetry
// need to send 6 times
#define DSHOT_CMD_SIGNAL_LINE_TELEMETRY_DISABLE					32	// disables commands 42 to 47
#define DSHOT_CMD_SIGNAL_LINE_TELEMETRY_ENABLE					33	// enables commands 42 to 47
#define DSHOT_CMD_SIGNAL_LINE_CONTINUOUS_ERPM_TELEMETRY			34	// continuous bidirectional DShot, send eRPM if normal DShot frame, enables commands 42 to 47
#define DSHOT_CMD_SIGNAL_LINE_CONTINUOUS_ERPM_PERIOD_TELEMETRY	35	// continuous bidirectional DShot, send eRPM period if normal DShot frame, enables commands 42 to 47

// Telemetry data for bidirectional DShot
#define DSHOT_CMD_SIGNAL_LINE_TEMPERATURE_TELEMETRY				42	// 1 degree Celsius per LSB
#define DSHOT_CMD_SIGNAL_LINE_VOLTAGE_TELEMETRY					43 	// 10mV per LSB, 40.95V max
#define DSHOT_CMD_SIGNAL_LINE_CURRENT_TELEMETRY					44 	// 100mA per LSB, 409.5A max
#define DSHOT_CMD_SIGNAL_LINE_CONSUMPTION_TELEMETRY				45	// 10mAh per LSB, 40.95Ah max
#define DSHOT_CMD_SIGNAL_LINE_ERPM_TELEMETRY					46	// 100erpm per LSB, 409500erpm max
#define DSHOT_CMD_SIGNAL_LINE_ERPM_PERIOD_TELEMETRY				47	// 16µs per LSB, 65520µs max

// Idle throttle value
#define DSHOT_STATIC_IDLE_THROTTLE_VALUE						158 // 5.5% of the throttle range


/* Enumeration */
typedef enum
{
    DSHOT150,
    DSHOT300,
    DSHOT600
} dshot_type_e;

// Enable telemetry bit
typedef enum
{
	TELEM_DISABLE,
	TELEM_ENABLE,
} telemetry_enabled_e;

// Maximum PID Loop Frequency
typedef enum
{
	TWOKHZ = 2000,
	FOURKHZ = 4000,
	EIGHTKHZ = 8000,
} max_pid_loop_frequency_e;

// Motor Direction
typedef enum
{
	DEFAULT_DIRECTION,
	REVERSED_DIRECTION,
} motor_direction_e;

// Motor Stop Enabled
typedef enum
{
	MTRSTP_DISABLED,
	MTRSTP_ENABLED,
} motor_stop_enabled_e;

// Idle Motors Enabled
typedef enum
{
	IDLE_DISABLED,
	IDLE_ENABLED,
} idle_enabled_e;

// USB Motor Write Enabled
typedef enum
{
	USB_MTR_DISABLED,
	USB_MTR_ENABLED,
} USB_motor_enabled_e;

// Controller Motor Write Enabled
typedef enum
{
	CNTRLR_MTR_DISABLED,
	CNTRLR_MTR_ENABLED,
} controller_motor_enabled_e;


/* Functions */
void dshot_init(dshot_type_e dshot_type);
void dshot_set_type(dshot_type_e dshot_type);
void dshot_write(uint16_t* motor_value);
void dshot_write_motor_one(uint16_t motor_value);
void dshot_write_motor_two(uint16_t motor_value);
void dshot_write_motor_three(uint16_t motor_value);
void dshot_write_motor_four(uint16_t motor_value);
void arm();
void enable_UART_telemetry();
void disable_UART_telemetry();
void switch_motor_direction();
void zero_throttle();
void dshot_set_idle_motor_value(float idle_percentage);
void dshot_idle_motor_one();
void dshot_idle_motor_two();
void dshot_idle_motor_three();
void dshot_idle_motor_four();
void dshot_switch_idle_motors(idle_enabled_e enabled);
void dshot_switch_idle_motor_one(idle_enabled_e enabled);
void dshot_switch_idle_motor_two(idle_enabled_e enabled);
void dshot_switch_idle_motor_three(idle_enabled_e enabled);
void dshot_switch_idle_motor_four(idle_enabled_e enabled);
void dshot_switch_usb_motors(USB_motor_enabled_e enabled);
void dshot_switch_usb_motor_one(USB_motor_enabled_e enabled);
void dshot_switch_usb_motor_two(USB_motor_enabled_e enabled);
void dshot_switch_usb_motor_three(USB_motor_enabled_e enabled);
void dshot_switch_usb_motor_four(USB_motor_enabled_e enabled);
void dshot_switch_controller_motors(controller_motor_enabled_e enabled);
void switch_motor_stop_enabled(motor_stop_enabled_e enabled);


bool dshot_get_armed();
uint32_t dshot_get_type();
uint32_t dshot_get_max_pid_loop_frequency();
uint32_t dshot_get_motor_direction();
uint32_t dshot_get_motor_stop();
uint32_t dshot_get_telemetry_enabled();
uint16_t dshot_get_master_throttle_value();
uint16_t dshot_get_motor_one_throttle_value();
uint16_t dshot_get_motor_two_throttle_value();
uint16_t dshot_get_motor_three_throttle_value();
uint16_t dshot_get_motor_four_throttle_value();
uint16_t dshot_get_idle_motor_value();
float dshot_get_idle_percentage();
idle_enabled_e dshot_get_idle_motor_one_enabled();
idle_enabled_e dshot_get_idle_motor_two_enabled();
idle_enabled_e dshot_get_idle_motor_three_enabled();
idle_enabled_e dshot_get_idle_motor_four_enabled();
USB_motor_enabled_e dshot_get_usb_motors_enabled();
USB_motor_enabled_e dshot_get_usb_motor_one_enabled();
USB_motor_enabled_e dshot_get_usb_motor_two_enabled();
USB_motor_enabled_e dshot_get_usb_motor_three_enabled();
USB_motor_enabled_e dshot_get_usb_motor_four_enabled();
controller_motor_enabled_e dshot_get_controller_motors_enabled();

#endif /* DSHOT_H */
