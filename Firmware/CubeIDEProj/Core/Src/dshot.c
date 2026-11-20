/*
 * stm32h7xx_hal_dshot.c
 *
 *  Created on: Feb 23, 2026
 *      Author: https://github.com/mokhwasomssi/stm32_hal_dshot
 */

#include "dshot.h"

/* Variables */
static uint32_t motor1_dmabuffer[DSHOT_DMA_BUFFER_SIZE];
static uint32_t motor2_dmabuffer[DSHOT_DMA_BUFFER_SIZE];
static uint32_t motor3_dmabuffer[DSHOT_DMA_BUFFER_SIZE];
static uint32_t motor4_dmabuffer[DSHOT_DMA_BUFFER_SIZE];

static uint16_t idle_throttle_value;
static uint16_t master_throttle_value;
static uint16_t motor_one_throttle_value;
static uint16_t motor_two_throttle_value;
static uint16_t motor_three_throttle_value;
static uint16_t motor_four_throttle_value;

static bool is_armed;

static dshot_type_e current_dshot_type;
static telemetry_enabled_e telemetry_enabled;
static max_pid_loop_frequency_e max_pid_loop_frequency;
static motor_direction_e motor_direction;
static motor_stop_enabled_e motor_stop_enabled;
static idle_enabled_e idle_motor_one_enabled;
static idle_enabled_e idle_motor_two_enabled;
static idle_enabled_e idle_motor_three_enabled;
static idle_enabled_e idle_motor_four_enabled;
static USB_motor_enabled_e usb_motor_one_enabled;
static USB_motor_enabled_e usb_motor_two_enabled;
static USB_motor_enabled_e usb_motor_three_enabled;
static USB_motor_enabled_e usb_motor_four_enabled;
static controller_motor_enabled_e controller_motors_enabled;

/* Static functions */
// dshot init
static uint32_t dshot_choose_type(dshot_type_e dshot_type);
static max_pid_loop_frequency_e dshot_choose_max_pid(dshot_type_e dshot_type);
static void dshot_set_timer(dshot_type_e dshot_type);
static void dshot_dma_tc_callback(DMA_HandleTypeDef *hdma);
static void dshot_put_tc_callback_function();
static void dshot_start_pwm();

// dshot write
static uint16_t dshot_prepare_packet(uint16_t value);
static void dshot_prepare_dmabuffer(uint32_t* motor_dmabuffer, uint16_t value);
static void dshot_prepare_dmabuffer_all();
static void dshot_dma_start();
static void dshot_dma_start_motor_one();
static void dshot_dma_start_motor_two();
static void dshot_dma_start_motor_three();
static void dshot_dma_start_motor_four();
static void dshot_enable_dma_request();
static void dshot_enable_dma_request_motor_one();
static void dshot_enable_dma_request_motor_two();
static void dshot_enable_dma_request_motor_three();
static void dshot_enable_dma_request_motor_four();
static void dshot_wait_dma(DMA_HandleTypeDef *h);

// dshot special functions
static void beep_one();
static void beep_two();
static void beep_three();

// Setter Functions
void dshot_init(dshot_type_e dshot_type)
{
	uint16_t val;

	//initialize EEPROM values
	if ( get_config_num(ESC_PROTOCOL, &val) == 0 )
	{
		dshot_set_timer( (dshot_type_e) val );
	}
	else
	{
		dshot_set_timer(dshot_type);
	}

	if ( get_config_num(MOTOR_DIR, &val) == 0 )
	{
		motor_direction = (motor_direction_e) val;
	}
	else
	{
		motor_direction = DEFAULT_DIRECTION;
	}

	//initialize all state variables
	telemetry_enabled = TELEM_DISABLE;
	motor_stop_enabled = MTRSTP_DISABLED;
	idle_throttle_value = DSHOT_STATIC_IDLE_THROTTLE_VALUE;
	master_throttle_value = DSHOT_MIN_THROTTLE;
	motor_one_throttle_value = DSHOT_MIN_THROTTLE;
	motor_two_throttle_value = DSHOT_MIN_THROTTLE;
	motor_three_throttle_value = DSHOT_MIN_THROTTLE;
	motor_four_throttle_value = DSHOT_MIN_THROTTLE;
	idle_motor_one_enabled = IDLE_DISABLED;
	idle_motor_two_enabled = IDLE_DISABLED;
	idle_motor_three_enabled = IDLE_DISABLED;
	idle_motor_four_enabled = IDLE_DISABLED;
	usb_motor_one_enabled = USB_MTR_DISABLED;
	usb_motor_two_enabled = USB_MTR_DISABLED;
	usb_motor_three_enabled = USB_MTR_DISABLED;
	usb_motor_four_enabled = USB_MTR_DISABLED;
	controller_motors_enabled = CNTRLR_MTR_DISABLED;
	is_armed = false;

	dshot_put_tc_callback_function();
	dshot_start_pwm();
}

void dshot_set_type(dshot_type_e dshot_type)
{
	if ( set_config_num(ESC_PROTOCOL, (int) dshot_type) != 0 )
	{
		return;
	}

	dshot_set_timer(dshot_type);
}

void dshot_write(uint16_t* motor_value)
{
	master_throttle_value = motor_value[4];
	motor_one_throttle_value = motor_value[0];
	motor_two_throttle_value = motor_value[1];
	motor_three_throttle_value = motor_value[2];
	motor_four_throttle_value = motor_value[3];

	// get the mutex lock so only one function can write at a time
	osStatus_t status = osMutexAcquire(DShotWrite_MutexHandle, osWaitForever);
	if (status == osOK)
	{
		dshot_prepare_dmabuffer_all(motor_value);
		dshot_dma_start();
		dshot_enable_dma_request();
		osMutexRelease(DShotWrite_MutexHandle);
	}
	else
	{
		Error_Handler();
	}

}

void dshot_write_motor_one(uint16_t motor_value)
{
	// get the mutex lock so only one function can write at a time
	osStatus_t status = osMutexAcquire(DShotWrite_MutexHandle, osWaitForever);
	if (status == osOK)
	{
		motor_one_throttle_value = motor_value;
		dshot_prepare_dmabuffer(motor1_dmabuffer, motor_value);
		dshot_dma_start_motor_one();
		dshot_enable_dma_request_motor_one();
		osMutexRelease(DShotWrite_MutexHandle);
	}
	else
	{
		Error_Handler();
	}
}

void dshot_write_motor_two(uint16_t motor_value)
{
	// get the mutex lock so only one function can write at a time
	osStatus_t status = osMutexAcquire(DShotWrite_MutexHandle, osWaitForever);
	if (status == osOK)
	{
		motor_two_throttle_value = motor_value;
		dshot_prepare_dmabuffer(motor2_dmabuffer, motor_value);
		dshot_dma_start_motor_two();
		dshot_enable_dma_request_motor_two();
		osMutexRelease(DShotWrite_MutexHandle);
	}
	else
	{
		Error_Handler();
	}
}

void dshot_write_motor_three(uint16_t motor_value)
{
	// get the mutex lock so only one function can write at a time
	osStatus_t status = osMutexAcquire(DShotWrite_MutexHandle, osWaitForever);
	if (status == osOK)
	{
		motor_three_throttle_value = motor_value;
		dshot_prepare_dmabuffer(motor3_dmabuffer, motor_value);
		dshot_dma_start_motor_three();
		dshot_enable_dma_request_motor_three();
		osMutexRelease(DShotWrite_MutexHandle);
	}
	else
	{
		Error_Handler();
	}
}

void dshot_write_motor_four(uint16_t motor_value)
{
	// get the mutex lock so only one function can write at a time
	osStatus_t status = osMutexAcquire(DShotWrite_MutexHandle, osWaitForever);
	if (status == osOK)
	{
		motor_four_throttle_value = motor_value;
		dshot_prepare_dmabuffer(motor4_dmabuffer, motor_value);
		dshot_dma_start_motor_four();
		dshot_enable_dma_request_motor_four();
		osMutexRelease(DShotWrite_MutexHandle);
	}
	else
	{
		Error_Handler();
	}
}

void arm()
{
	beep_one();
	//260 ms ?
	osDelay(260);
	beep_two();
	//260 ms ?
	osDelay(260);
	beep_three();
	//260 ms ?
	osDelay(260);

	zero_throttle();
	//520 ms ? for the low beep and high beep
	osDelay(520);

	is_armed = true;

	// if motor stop is disabled after arming, idle the motors
	if (motor_stop_enabled == MTRSTP_DISABLED)
	{
		dshot_switch_idle_motors(IDLE_ENABLED);
	}

	log_write(LOG_INFO, DSHOT, DSHOT_ARM, (uint8_t) is_armed);
}

void zero_throttle()
{
	uint16_t motor_values[] = {DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP};
	dshot_write(motor_values);
}

void enable_UART_telemetry()
{
	telemetry_enabled = TELEM_ENABLE;
	log_write(LOG_INFO, DSHOT, DSHOT_ENABLE_TELEM, (uint8_t) telemetry_enabled);
}


void disable_UART_telemetry()
{
	telemetry_enabled = TELEM_DISABLE;
	log_write(LOG_INFO, DSHOT, DSHOT_ENABLE_TELEM, (uint8_t) telemetry_enabled);
}

void switch_motor_direction()
{
	switch(motor_direction)
	{
		case(REVERSED_DIRECTION):
		{
			if ( set_config_num(MOTOR_DIR, (int) DEFAULT_DIRECTION) != 0 )
			{
				return;
			}

			motor_direction = DEFAULT_DIRECTION;
			uint16_t motor_values[] = {DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1};
			dshot_write(motor_values);
			break;
		}

		default:
		case(DEFAULT_DIRECTION):
		{
			if ( set_config_num(MOTOR_DIR, (int) REVERSED_DIRECTION) != 0 )
			{
				return;
			}

			motor_direction = REVERSED_DIRECTION;
			uint16_t motor_values[] = {DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2};
			dshot_write(motor_values);
			break;
		}
	}

	log_write(LOG_INFO, DSHOT, DSHOT_SWITCH_MTR_DIR, (uint8_t) motor_direction);
}

void dshot_set_idle_motor_value(float idle_percentage)
{
	// TODO
	// might need to be rounded to a whole number
	uint16_t idle_value = ((idle_percentage / 100.0) * 2000.0) + 48;

	// if the value sent is greater than the max throttle value, set to the max throttle value
	if (idle_value > DSHOT_MAX_THROTTLE)
	{
		idle_throttle_value = DSHOT_MAX_THROTTLE;
	}
	// if the value sent is less than the minimum throttle value, set to the min throttle value
	else if (idle_value < DSHOT_MIN_THROTTLE)
	{
		idle_throttle_value = DSHOT_MIN_THROTTLE;
	}
	else
	{
		idle_throttle_value = idle_value;
	}
}

void dshot_idle_motor_one()
{
	dshot_write_motor_one(DSHOT_STATIC_IDLE_THROTTLE_VALUE);
}

void dshot_idle_motor_two()
{
	dshot_write_motor_two(DSHOT_STATIC_IDLE_THROTTLE_VALUE);
}

void dshot_idle_motor_three()
{
	dshot_write_motor_three(DSHOT_STATIC_IDLE_THROTTLE_VALUE);
}

void dshot_idle_motor_four()
{
	dshot_write_motor_four(DSHOT_STATIC_IDLE_THROTTLE_VALUE);
}


void dshot_switch_idle_motors(idle_enabled_e enabled)
{
	log_write(LOG_INFO, DSHOT, DSHOT_MTR_IDLE, (uint8_t) enabled);
	
	// set off the semaphores if enabling idle motors, the drone is armed, and the semaphores aren't already released
	if (enabled == IDLE_ENABLED && is_armed == true)
	{
		// make sure the USB nor the controller aren't driving the motors, and if it is, turn it off
		dshot_switch_usb_motors(USB_MTR_DISABLED);
		dshot_switch_controller_motors(CNTRLR_MTR_DISABLED);

		if (idle_motor_one_enabled == IDLE_DISABLED)
		{
			idle_motor_one_enabled = enabled;
		}
		if (idle_motor_two_enabled == IDLE_DISABLED)
		{
			idle_motor_two_enabled = enabled;
		}
		if (idle_motor_three_enabled == IDLE_DISABLED)
		{
			idle_motor_three_enabled = enabled;
		}
		if (idle_motor_four_enabled == IDLE_DISABLED)
		{
			idle_motor_four_enabled = enabled;
		}

		osSemaphoreRelease(IdleMotorsSemHandle);
	}
	else
	{
		idle_motor_one_enabled = enabled;
		idle_motor_two_enabled = enabled;
		idle_motor_three_enabled = enabled;
		idle_motor_four_enabled = enabled;
	}
}

void dshot_switch_idle_motor_one(idle_enabled_e enabled)
{
	// set off the semaphores if enabling idle motors, the drone is armed, and the semaphores aren't already released
	if (enabled == IDLE_ENABLED && is_armed == true && idle_motor_one_enabled == IDLE_DISABLED)
	{
		// make sure the USB isn't driving the motors, and if it is, turn it off
		dshot_switch_usb_motor_one(USB_MTR_DISABLED);
		idle_motor_one_enabled = enabled;
		osSemaphoreRelease(IdleMotorsSemHandle);
	}
	else
	{
		idle_motor_one_enabled = enabled;
	}
}

void dshot_switch_idle_motor_two(idle_enabled_e enabled)
{
	// set off the semaphores if enabling idle motors, the drone is armed, and the semaphores aren't already released
	if (enabled == IDLE_ENABLED && is_armed == true && idle_motor_two_enabled == IDLE_DISABLED)
	{
		// make sure the USB isn't driving the motors, and if it is, turn it off
		dshot_switch_usb_motor_two(USB_MTR_DISABLED);
		idle_motor_two_enabled = enabled;
		osSemaphoreRelease(IdleMotorsSemHandle);
	}
	else
	{
		idle_motor_two_enabled = enabled;
	}
}

void dshot_switch_idle_motor_three(idle_enabled_e enabled)
{
	// set off the semaphores if enabling idle motors, the drone is armed, and the semaphores aren't already released
	if (enabled == IDLE_ENABLED && is_armed == true && idle_motor_three_enabled == IDLE_DISABLED)
	{
		// make sure the USB isn't driving the motors, and if it is, turn it off
		dshot_switch_usb_motor_three(USB_MTR_DISABLED);
		idle_motor_three_enabled = enabled;
		osSemaphoreRelease(IdleMotorsSemHandle);
	}
	else
	{
		idle_motor_three_enabled = enabled;
	}
}

void dshot_switch_idle_motor_four(idle_enabled_e enabled)
{
	// set off the semaphores if enabling idle motors, the drone is armed, and the semaphores aren't already released
	if (enabled == IDLE_ENABLED && is_armed == true && idle_motor_four_enabled == IDLE_DISABLED)
	{
		// make sure the USB isn't driving the motors, and if it is, turn it off
		dshot_switch_usb_motor_four(USB_MTR_DISABLED);
		idle_motor_four_enabled = enabled;
		osSemaphoreRelease(IdleMotorsSemHandle);
	}
	else
	{
		idle_motor_four_enabled = enabled;
	}
}

void dshot_switch_usb_motors(USB_motor_enabled_e enabled)
{
	usb_motor_one_enabled = enabled;
	usb_motor_two_enabled = enabled;
	usb_motor_three_enabled = enabled;
	usb_motor_four_enabled = enabled;
	
	log_write(LOG_INFO, DSHOT, DSHOT_APP, (uint8_t) enabled);
}

void dshot_switch_usb_motor_one(USB_motor_enabled_e enabled)
{
	usb_motor_one_enabled = enabled;
}

void dshot_switch_usb_motor_two(USB_motor_enabled_e enabled)
{
	usb_motor_two_enabled = enabled;
}

void dshot_switch_usb_motor_three(USB_motor_enabled_e enabled)
{
	usb_motor_three_enabled = enabled;
}

void dshot_switch_usb_motor_four(USB_motor_enabled_e enabled)
{
	usb_motor_four_enabled = enabled;
}

void dshot_switch_controller_motors(controller_motor_enabled_e enabled)
{
	controller_motors_enabled = enabled;
	log_write(LOG_INFO, DSHOT, DSHOT_CONTROLER, (uint8_t) enabled);
}

void switch_motor_stop_enabled(motor_stop_enabled_e enabled)
{
	if (enabled)
	{
		// if any of the motors are currently idling, stop them
		dshot_switch_idle_motors(IDLE_DISABLED);
	}

	else
	{
		// idle the motors
		dshot_switch_idle_motors(IDLE_ENABLED);
	}

	motor_stop_enabled = enabled;
	log_write(LOG_INFO, DSHOT, DSHOT_MTR_STP, (uint8_t) enabled);
}

// Getter Functions
uint32_t dshot_get_type()
{
	return current_dshot_type;
}

uint32_t dshot_get_max_pid_loop_frequency()
{
	return max_pid_loop_frequency;
}

uint32_t dshot_get_motor_direction()
{
	return motor_direction;
}

uint32_t dshot_get_motor_stop()
{
	return motor_stop_enabled;
}

uint32_t dshot_get_telemetry_enabled()
{
	return telemetry_enabled;
}

uint16_t dshot_get_master_throttle_value()
{
	return master_throttle_value;
}

uint16_t dshot_get_motor_one_throttle_value()
{
	return motor_one_throttle_value;
}

uint16_t dshot_get_motor_two_throttle_value()
{
	return motor_two_throttle_value;
}

uint16_t dshot_get_motor_three_throttle_value()
{
	return motor_three_throttle_value;
}

uint16_t dshot_get_motor_four_throttle_value()
{
	return motor_four_throttle_value;
}

float dshot_get_idle_percentage()
{
	if (idle_throttle_value == 48)
	{
		return 0;
	}
	else
	{
		return (((float)idle_throttle_value - 48) / 2000.0) * 100.0;
	}
}

uint16_t dshot_get_idle_motor_value()
{
	return idle_throttle_value;
}

bool dshot_get_armed()
{
	return is_armed;
}

idle_enabled_e dshot_get_idle_motor_one_enabled()
{
	return idle_motor_one_enabled;
}

idle_enabled_e dshot_get_idle_motor_two_enabled()
{
	return idle_motor_two_enabled;
}

idle_enabled_e dshot_get_idle_motor_three_enabled()
{
	return idle_motor_three_enabled;
}

idle_enabled_e dshot_get_idle_motor_four_enabled()
{
	return idle_motor_four_enabled;
}


USB_motor_enabled_e dshot_get_usb_motors_enabled()
{
	if ((usb_motor_one_enabled && usb_motor_two_enabled && usb_motor_three_enabled && usb_motor_four_enabled) == USB_MTR_DISABLED)
	{
		return USB_MTR_DISABLED;
	}
	else
	{
		return USB_MTR_ENABLED;
	}
}

USB_motor_enabled_e dshot_get_usb_motor_one_enabled()
{
	return usb_motor_one_enabled;
}

USB_motor_enabled_e dshot_get_usb_motor_two_enabled()
{
	return usb_motor_two_enabled;
}

USB_motor_enabled_e dshot_get_usb_motor_three_enabled()
{
	return usb_motor_three_enabled;
}

USB_motor_enabled_e dshot_get_usb_motor_four_enabled()
{
	return usb_motor_four_enabled;
}

controller_motor_enabled_e dshot_get_controller_motors_enabled()
{
	return controller_motors_enabled;
}

// Static functions
static uint32_t dshot_choose_type(dshot_type_e dshot_type)
{
	switch (dshot_type)
	{
		case(DSHOT600):
				return DSHOT600_HZ;

		case(DSHOT300):
				return DSHOT300_HZ;

		default:
		case(DSHOT150):
				return DSHOT150_HZ;
	}
}

static max_pid_loop_frequency_e dshot_choose_max_pid(dshot_type_e dshot_type)
{
	switch (dshot_type)
	{
		case(DSHOT600):
				return EIGHTKHZ;

		case(DSHOT300):
				return FOURKHZ;

		default:
		case(DSHOT150):
				return TWOKHZ;
	}
}

static void dshot_set_timer(dshot_type_e dshot_type)
{
	// Set current DShot type
	current_dshot_type = dshot_type;

	uint16_t dshot_prescaler;
	uint32_t timer_clock = TIMER_CLOCK;
	float type = dshot_choose_type(dshot_type) + 0.01f;

	// Calculate prescaler by dshot type
	dshot_prescaler = lrintf((float) timer_clock / type) - 1;

	// Set the max PID loop frequency
	max_pid_loop_frequency = dshot_choose_max_pid(dshot_type);

	// All the motors share the same timer, so only need to set the prescaler and autoreload once
	__HAL_TIM_SET_PRESCALER(MOTOR_TIM, dshot_prescaler);  //dshot_prescaler);
	__HAL_TIM_SET_AUTORELOAD(MOTOR_TIM, MOTOR_BITLENGTH);
}

// __HAL_TIM_DISABLE_DMA is needed to eliminate the delay between different dshot signals
// I don't know why :(
static void dshot_dma_tc_callback(DMA_HandleTypeDef *hdma)
{


	TIM_HandleTypeDef *htim = (TIM_HandleTypeDef *)((DMA_HandleTypeDef *)hdma)->Parent;

	if (hdma == htim->hdma[TIM_DMA_ID_CC1])
	{
		__HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC1);
	}
	else if(hdma == htim->hdma[TIM_DMA_ID_CC2])
	{
		__HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC2);
	}
	else if(hdma == htim->hdma[TIM_DMA_ID_CC3])
	{
		__HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC3);
	}
	else if(hdma == htim->hdma[TIM_DMA_ID_CC4])
	{
		__HAL_TIM_DISABLE_DMA(htim, TIM_DMA_CC4);
	}
}

static void dshot_put_tc_callback_function()
{
	// TIM_DMA_ID_CCx depends on timer channel
	MOTOR_TIM->hdma[TIM_DMA_ID_CC1]->XferCpltCallback = dshot_dma_tc_callback;
	MOTOR_TIM->hdma[TIM_DMA_ID_CC2]->XferCpltCallback = dshot_dma_tc_callback;
	MOTOR_TIM->hdma[TIM_DMA_ID_CC3]->XferCpltCallback = dshot_dma_tc_callback;
	MOTOR_TIM->hdma[TIM_DMA_ID_CC4]->XferCpltCallback = dshot_dma_tc_callback;
}

static void dshot_start_pwm()
{
	// Start the timer channel now.
    // Enabling/disabling DMA request can restart a new cycle without PWM start/stop.
  	HAL_TIM_PWM_Start(MOTOR_TIM, MOTOR_1_TIM_CHANNEL);
  	HAL_TIM_PWM_Start(MOTOR_TIM, MOTOR_2_TIM_CHANNEL);
	HAL_TIM_PWM_Start(MOTOR_TIM, MOTOR_3_TIM_CHANNEL);
	HAL_TIM_PWM_Start(MOTOR_TIM, MOTOR_4_TIM_CHANNEL);
}

static uint16_t dshot_prepare_packet(uint16_t value)
{
	uint16_t packet;

	// if the value sent is greater than the max throttle value, set to the max throttle value
	if (value > DSHOT_MAX_THROTTLE)
	{
		value = DSHOT_MAX_THROTTLE;
	}
	// if the value sent is less than the minimum throttle value, set to the min throttle value
	else if (value < DSHOT_MIN_THROTTLE)
	{
		// TODO
		// Do we want the minimum value to actually be the idle value?
		value = DSHOT_MIN_THROTTLE;
	}

	packet = (value << 1) | (telemetry_enabled);

	// compute checksum
	unsigned csum = packet;
	unsigned csum_data = packet;

	for (int i = 0; i < 3; i++)
	{
        csum_data >>= 4;
        csum ^=  csum_data; // xor data by nibbles
	}

	csum &= 0xf;
	packet = (packet << 4) | csum;

	return packet;
}

// Convert 16 bits packet to 16 pwm signal
static void dshot_prepare_dmabuffer(uint32_t* motor_dmabuffer, uint16_t value)
{
	uint16_t packet;
	packet = dshot_prepare_packet(value);

	for(int i = 0; i < 16; i++)
	{
		motor_dmabuffer[i] = (packet & 0x8000) ? MOTOR_BIT_1 : MOTOR_BIT_0;
		packet <<= 1;
	}

	motor_dmabuffer[16] = 0;
	motor_dmabuffer[17] = 0;
}

static void dshot_prepare_dmabuffer_all(uint16_t* motor_value)
{
	dshot_prepare_dmabuffer(motor1_dmabuffer, motor_value[0]);
	dshot_prepare_dmabuffer(motor2_dmabuffer, motor_value[1]);
	dshot_prepare_dmabuffer(motor3_dmabuffer, motor_value[2]);
	dshot_prepare_dmabuffer(motor4_dmabuffer, motor_value[3]);
}

static void dshot_dma_start()
{
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC1]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC1], (uint32_t)motor1_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR1, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
	    Error_Handler();
	  }
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC2]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC2], (uint32_t)motor2_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR2, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC3]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC3], (uint32_t)motor3_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR3, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC4]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC4], (uint32_t)motor4_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR4, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_one()
{
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC1]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC1], (uint32_t)motor1_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR1, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_two()
{
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC2]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC2], (uint32_t)motor2_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR2, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_three()
{
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC3]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC3], (uint32_t)motor3_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR3, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_four()
{
	dshot_wait_dma(MOTOR_TIM->hdma[TIM_DMA_ID_CC4]);
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC4], (uint32_t)motor4_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR4, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_enable_dma_request()
{
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC1);
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC2);
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC3);
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC4);
}

static void dshot_enable_dma_request_motor_one()
{
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC1);
}

static void dshot_enable_dma_request_motor_two()
{
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC2);
}

static void dshot_enable_dma_request_motor_three()
{
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC3);
}

static void dshot_enable_dma_request_motor_four()
{
	__HAL_TIM_ENABLE_DMA(MOTOR_TIM, TIM_DMA_CC4);
}

static void beep_one()
{
	uint16_t motor_values[] = {DSHOT_CMD_BEEP1, DSHOT_CMD_BEEP1, DSHOT_CMD_BEEP1, DSHOT_CMD_BEEP1};
	dshot_write(motor_values);
}

static void beep_two()
{
	uint16_t motor_values[] = {DSHOT_CMD_BEEP2, DSHOT_CMD_BEEP2, DSHOT_CMD_BEEP2, DSHOT_CMD_BEEP2};
	dshot_write(motor_values);
}

static void beep_three()
{
	uint16_t motor_values[] = {DSHOT_CMD_BEEP3, DSHOT_CMD_BEEP3, DSHOT_CMD_BEEP3, DSHOT_CMD_BEEP3};
	dshot_write(motor_values);
}

static void dshot_wait_dma(DMA_HandleTypeDef *h)
{
    uint32_t t0 = HAL_GetTick();
    while (HAL_DMA_GetState(h) != HAL_DMA_STATE_READY && (HAL_GetTick() - t0) < 2) {}
}
