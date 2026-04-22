#include <stdio.h>
#include <stdint.h>
#include "MMC5983MA.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"


int MMC5983MA_checkChipID(void){
//This function is for verifying the Mag is connected and transmitting data
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = MMC5983MA_readRegister(MMC5983MA_CHIPID) & 0xFF;

	if(chipIDRecieved != 0x30){
		//doesn't match 0x30, number got from pg 16 user Manual
	    printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}
