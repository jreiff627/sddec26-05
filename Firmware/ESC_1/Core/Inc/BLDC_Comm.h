#ifndef BLDC_COMM_H
#define BLDC_COMM_H

//#include "stm32g0xx_hal_uart.h"
#include "main.h"

#define CRC16_INIT  0xFFFFu



int UART_writeByte(uint8_t reg, uint8_t* value);
int BLDC_writeByte_Dummy();

void Telem_Service(void);
static uint8_t crc8_kiss(const uint8_t *p, uint8_t n);


#endif

