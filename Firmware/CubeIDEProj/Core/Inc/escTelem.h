#ifndef ESCTELEM_H_
#define ESCTELEM_H_

#include <stdint.h>
#include <stdbool.h>
#include "stm32h7xx_hal.h"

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

#endif /*ESCTELEM_H_*/
