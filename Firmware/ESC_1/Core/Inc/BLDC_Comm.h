#ifndef BLDC_COMM_H
#define BLDC_COMM_H

//#include "stm32g0xx_hal_uart.h"
#include "main.h"

int UART_writeByte(uint8_t reg, uint8_t* value);
int BLDC_writeByte();

#endif

