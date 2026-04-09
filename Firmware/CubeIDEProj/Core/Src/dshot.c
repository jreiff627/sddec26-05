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
static motor_stop_enabled_e motor_one_stop_enabled;
static motor_stop_enabled_e motor_two_stop_enabled;
static motor_stop_enabled_e motor_three_stop_enabled;
static motor_stop_enabled_e motor_four_stop_enabled;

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

// dshot special functions
static void beep_one();
static void beep_two();
static void beep_three();

// Setter Functions
void dshot_init(dshot_type_e dshot_type)
{
	//initialize all state variables
	telemetry_enabled = TELEM_DISABLE;
	motor_direction = DEFAULT_DIRECTION;
	motor_stop_enabled = MTRSTP_DISABLED;
	motor_one_stop_enabled = MTRSTP_DISABLED;
	motor_two_stop_enabled = MTRSTP_DISABLED;
	motor_three_stop_enabled = MTRSTP_DISABLED;
	motor_four_stop_enabled = MTRSTP_DISABLED;
	idle_throttle_value = DSHOT_STATIC_IDLE_THROTTLE_VALUE;
	master_throttle_value = DSHOT_MIN_THROTTLE;
	motor_one_throttle_value = DSHOT_MIN_THROTTLE;
	motor_two_throttle_value = DSHOT_MIN_THROTTLE;
	motor_three_throttle_value = DSHOT_MIN_THROTTLE;
	motor_four_throttle_value = DSHOT_MIN_THROTTLE;
	is_armed = false;

	dshot_set_timer(dshot_type);
	dshot_put_tc_callback_function();
	dshot_start_pwm();
}

void dshot_set_type(dshot_type_e dshot_type)
{
	dshot_set_timer(dshot_type);
}

void dshot_write(uint16_t* motor_value)
{
	master_throttle_value = motor_value[0];
	motor_one_throttle_value = motor_value[0];
	motor_two_throttle_value = motor_value[1];
	motor_three_throttle_value = motor_value[2];
	motor_four_throttle_value = motor_value[3];

	dshot_prepare_dmabuffer_all(motor_value);
	dshot_dma_start();
	dshot_enable_dma_request();

}

void dshot_write_motor_one(uint16_t motor_value)
{
	motor_one_throttle_value = motor_value;
	dshot_prepare_dmabuffer(motor1_dmabuffer, motor_value);
	dshot_dma_start_motor_one();
	dshot_enable_dma_request_motor_one();
}

void dshot_write_motor_two(uint16_t motor_value)
{
	motor_two_throttle_value = motor_value;
	dshot_prepare_dmabuffer(motor2_dmabuffer, motor_value);
	dshot_dma_start_motor_two();
	dshot_enable_dma_request_motor_two();
}

void dshot_write_motor_three(uint16_t motor_value)
{
	motor_three_throttle_value = motor_value;
	dshot_prepare_dmabuffer(motor3_dmabuffer, motor_value);
	dshot_dma_start_motor_three();
	dshot_enable_dma_request_motor_three();
}

void dshot_write_motor_four(uint16_t motor_value)
{
	motor_four_throttle_value = motor_value;
	dshot_prepare_dmabuffer(motor4_dmabuffer, motor_value);
	dshot_dma_start_motor_four();
	dshot_enable_dma_request_motor_four();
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
}

void zero_throttle()
{
	uint16_t motor_values[] = {DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP, DSHOT_CMD_MOTOR_STOP};
	dshot_write(motor_values);
}

void enable_UART_telemetry()
{
	telemetry_enabled = TELEM_ENABLE;
}


void disable_UART_telemetry()
{
	telemetry_enabled = TELEM_DISABLE;
}

void switch_motor_direction()
{
	switch(motor_direction)
	{
		case(REVERSED_DIRECTION):
		{
			motor_direction = DEFAULT_DIRECTION;
			uint16_t motor_values[] = {DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1, DSHOT_CMD_SPIN_DIRECTION_1};
			dshot_write(motor_values);
			break;
		}

		default:
		case(DEFAULT_DIRECTION):
		{
			motor_direction = REVERSED_DIRECTION;
			uint16_t motor_values[] = {DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2, DSHOT_CMD_SPIN_DIRECTION_2};
			dshot_write(motor_values);
			break;
		}
	}

}

void dshot_set_idle_motor_value(uint16_t idle_value)
{
	idle_throttle_value = idle_value;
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

void switch_motor_stop_enabled(motor_stop_enabled_e enabled)
{
	// If motor stop is currently enabled, disable it
	if (enabled == MTRSTP_ENABLED)
	{
		motor_stop_enabled = MTRSTP_ENABLED;
		motor_one_stop_enabled = MTRSTP_ENABLED;
		motor_two_stop_enabled = MTRSTP_ENABLED;
		motor_three_stop_enabled = MTRSTP_ENABLED;
		motor_four_stop_enabled = MTRSTP_ENABLED;
	}

	// If motor stop is currently disable, enabled it
	else
	{
		motor_stop_enabled = MTRSTP_DISABLED;
		motor_one_stop_enabled = MTRSTP_DISABLED;
		motor_two_stop_enabled = MTRSTP_DISABLED;
		motor_three_stop_enabled = MTRSTP_DISABLED;
		motor_four_stop_enabled = MTRSTP_DISABLED;
	}
}

void switch_motor_one_stop_enabled()
{
	// If motor stop for motor one is currently enabled, disable it
	if (motor_one_stop_enabled)
	{
		// if all the motors are currently stopped, and just motor 1 is idled, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_ENABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_one_stop_enabled = MTRSTP_DISABLED;

		// if by disabling motor 1, all the motors are now disabled, the overall motor state becomes disabled
		if ((motor_one_stop_enabled | motor_two_stop_enabled | motor_three_stop_enabled | motor_four_stop_enabled) == 0)
		{
			motor_stop_enabled = MTRSTP_DISABLED;
		}
	}

	// Else enabled it
	else
	{
		// if all the motors are currently idled, and just motor 1 is stopped, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_DISABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_one_stop_enabled = MTRSTP_ENABLED;

		// if by enabling motor 1, all the motors are now enabled, the overall motor state becomes enabled
		if ((motor_one_stop_enabled & motor_two_stop_enabled & motor_three_stop_enabled & motor_four_stop_enabled) == 1)
		{
			motor_stop_enabled = MTRSTP_ENABLED;
		}
	}
}

void switch_motor_two_stop_enabled()
{
	// If motor stop for motor two is currently enabled, disable it
	if (motor_two_stop_enabled)
	{
		// if all the motors are currently stopped, and just motor 2 is idled, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_ENABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_two_stop_enabled = MTRSTP_DISABLED;

		// if by disabling motor 2, all the motors are now disabled, the overall motor state becomes disabled
		if ((motor_one_stop_enabled | motor_two_stop_enabled | motor_three_stop_enabled | motor_four_stop_enabled) == 0)
		{
			motor_stop_enabled = MTRSTP_DISABLED;
		}
	}

	// Else enabled it
	else
	{
		// if all the motors are currently idled, and just motor 2 is stopped, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_DISABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_two_stop_enabled = MTRSTP_ENABLED;

		// if by enabling motor 2, all the motors are now enabled, the overall motor state becomes enabled
		if ((motor_one_stop_enabled & motor_two_stop_enabled & motor_three_stop_enabled & motor_four_stop_enabled) == 1)
		{
			motor_stop_enabled = MTRSTP_ENABLED;
		}
	}
}

void switch_motor_three_stop_enabled()
{
	// If motor stop for motor three is currently enabled, disable it
	if (motor_three_stop_enabled)
	{
		// if all the motors are currently stopped, and just motor 3 is idled, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_ENABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_three_stop_enabled = MTRSTP_DISABLED;

		// if by disabling motor 3, all the motors are now disabled, the overall motor state becomes disabled
		if ((motor_one_stop_enabled | motor_two_stop_enabled | motor_three_stop_enabled | motor_four_stop_enabled) == 0)
		{
			motor_stop_enabled = MTRSTP_DISABLED;
		}
	}

	// Else enabled it
	else
	{
		// if all the motors are currently idled, and just motor 3 is stopped, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_DISABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_three_stop_enabled = MTRSTP_ENABLED;

		// if by enabling motor 3, all the motors are now enabled, the overall motor state becomes enabled
		if ((motor_one_stop_enabled & motor_two_stop_enabled & motor_three_stop_enabled & motor_four_stop_enabled) == 1)
		{
			motor_stop_enabled = MTRSTP_ENABLED;
		}
	}
}

void switch_motor_four_stop_enabled()
{
	// If motor stop for motor four is currently enabled, disable it
	if (motor_four_stop_enabled)
	{
		// if all the motors are currently stopped, and just motor 4 is idled, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_ENABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_four_stop_enabled = MTRSTP_DISABLED;

		// if by disabling motor 4, all the motors are now disabled, the overall motor state becomes disabled
		if ((motor_one_stop_enabled | motor_two_stop_enabled | motor_three_stop_enabled | motor_four_stop_enabled) == 0)
		{
			motor_stop_enabled = MTRSTP_DISABLED;
		}
	}

	// Else enabled it
	else
	{
		// if all the motors are currently idled, and just motor 4 is stopped, the the overall motors stop state becomes mixed
		if (motor_stop_enabled == MTRSTP_DISABLED)
		{
			motor_stop_enabled = MTRSTP_MIXED;
		}

		motor_four_stop_enabled = MTRSTP_ENABLED;

		// if by enabling motor 4, all the motors are now enabled, the overall motor state becomes enabled
		if ((motor_one_stop_enabled & motor_two_stop_enabled & motor_three_stop_enabled & motor_four_stop_enabled) == 1)
		{
			motor_stop_enabled = MTRSTP_ENABLED;
		}
	}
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


uint16_t dshot_get_idle_motor_value()
{
	return idle_throttle_value;
}

uint32_t dshot_get_motor_one_stop()
{
	return motor_one_stop_enabled;
}

uint32_t dshot_get_motor_two_stop()
{
	return motor_two_stop_enabled;
}

uint32_t dshot_get_motor_three_stop()
{
	return motor_three_stop_enabled;
}

uint32_t dshot_get_motor_four_stop()
{
	return motor_four_stop_enabled;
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

uint32_t dshot_get_idle_percentage()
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

bool dshot_get_armed()
{
	return is_armed;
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

	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC1], (uint32_t)motor1_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR1, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
	    Error_Handler();
	  }
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC2], (uint32_t)motor2_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR2, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC3], (uint32_t)motor3_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR3, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC4], (uint32_t)motor4_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR4, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_one()
{
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC1], (uint32_t)motor1_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR1, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_two()
{
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC2], (uint32_t)motor2_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR2, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_three()
{
	if (HAL_DMA_Start_IT(MOTOR_TIM->hdma[TIM_DMA_ID_CC3], (uint32_t)motor3_dmabuffer, (uint32_t)&MOTOR_TIM->Instance->CCR3, DSHOT_DMA_BUFFER_SIZE) != HAL_OK)
	  {
		Error_Handler();
	  }
}

static void dshot_dma_start_motor_four()
{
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
