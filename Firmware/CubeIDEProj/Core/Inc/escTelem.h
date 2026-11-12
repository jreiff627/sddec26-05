#ifndef ESCTELEM_H_
#define ESCTELEM_H_

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "stm32h7xx_hal.h"
#include "main.h"
#include "cmsis_os.h"
#include "logging.h"
#include "dshot.h"

#define ESC_PKT_LEN             10
#define ESC_RX_BUF_LEN          32
#define ESC_STALE_MS            2500
#define ESC_NUM_MOTORS          4
#define MIN_CELL_VOLTAGE        12000U // in millivolts
#define WARNING_CELL_VOLTAGE    14000U // in millivolts
#define BATT_CAPACITY           16800U // in millivolts

typedef struct {
	uint8_t  motor_id;
    float    voltage;       // V
    float    current;       // A
    uint16_t consumption;   // mAh
    uint32_t erpm;
    uint32_t last_update_ms;
} esc_telem_t;


void esc_telem_init(void);
void esc_telem_rx_event(uint16_t size);
void esc_telem_error(void);

// returns true if the data is fresh
bool esc_telem_get_motor(uint8_t motor, esc_telem_t *out);
void esc_telem_process(void);

// debug counters
uint32_t esc_telem_get_good_count(void);
uint32_t esc_telem_get_bad_count(void);

// void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart);
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size);

// Battery getters
uint16_t get_min_cell_volt( void );
uint16_t get_warning_cell_volt( void );
uint16_t get_batt_capacity( void );

// Battery setters
void set_min_cell_volt( uint16_t mvolts );
void set_warning_cell_volt( uint16_t mvolts );
void set_batt_capacity( uint16_t mvolts );

#endif /*ESCTELEM_H_*/
