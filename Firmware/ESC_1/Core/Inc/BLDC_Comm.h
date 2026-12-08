#ifndef BLDC_COMM_H
#define BLDC_COMM_H

//#include "stm32g0xx_hal_uart.h"
#include "main.h"
#include <stdbool.h>


//variables
extern volatile uint16_t g_batt_cV;

int UART_writeByte(uint8_t reg, uint8_t* value);
int BLDC_writeByte();
void Telem_Service();
void Sense_Init();
void Sense_Update();

#endif

