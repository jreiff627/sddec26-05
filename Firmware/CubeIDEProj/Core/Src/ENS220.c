/*
 * ENS220.c
 *
 *  Created on: Dec 4, 2025
 *      Author: Jessica
 */

#include <stdio.h>
#include <stdint.h>
#include "ENS220.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

int ENS220_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
	switch ( HAL_I2C_Mem_Read( &hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_30S_DELAY ) )
	{
		case HAL_OK:
			return 1;
			break;
		case HAL_BUSY:
			return -1;
		default:
    		return 0;
			break;
	}
}

int ENS220_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
    if (HAL_I2C_Mem_Write(&hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                          pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    return -1;
}

void ENS220_write8(uint8_t reg, uint8_t value)
{
    if (ENS220_WriteBytes(ENS220_I2C_ADDR, reg, &value, 1) != 0) {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

uint8_t ENS220_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (ENS220_ReadBytes(ENS220_I2C_ADDR, reg, &val, 1) == 0) 
	{
        printf("I2C Read Error at reg 0x%02X\n", reg);
    }
	else if(ENS220_ReadBytes(ENS220_I2C_ADDR, reg, &val, 1) == -1)
	{
		printf("Peripheral currently locked");
	}
    return val;
}

int ENS220_init(void){
    if (ENS220_checkChipID() != 1) return -1;

	if (ENS220_softReset() != 0) return -1;

	if (ENS220_measConfig() != 0) return -1;

    ENS220_write8(ENS220_modeConfigReg, 0x13);

	return 0;
}


int ENS220_softReset(void){
	//Function for reseting the ENS220 -- pg. 28 of User Manual see Table 12
	ENS220_write8(ENS220_modeConfigReg, 0x08);
	HAL_Delay(20);

	//turn high power mode on
	ENS220_write8(ENS220_modeConfigReg, 0x80);
	HAL_Delay(20);

	return 0;
}


int ENS220_measConfig(void){
	uint8_t config = 0;

	config = ENS220_read8(ENS220_measConfigReg);

	config &= 0xE0; //preserve bits 5:7
	config |= 0x1B; //setting based on Table 35

	ENS220_write8(ENS220_measConfigReg, config);

	return 0;
}

float ENS220_readTemp_poll(void){
	uint8_t status = 0;
	int timeOut = 1000;

	status = ENS220_read8(ENS220_deviceStatReg);

	while ( !(status & 0x01) ){
		timeOut--;

		//poll until flag
		status = ENS220_read8(ENS220_deviceStatReg);

		if(timeOut <= 1){
			printf("ENS220 Read Temp Timed out");
			return -1;
		}
	}

	uint8_t tempL = ENS220_read8(ENS220_tempOutLReg);
	uint8_t tempH = ENS220_read8(ENS220_tempOutHReg);

	uint16_t rawTemp = (tempH << 8) | tempL; //bit magic

	//conversion provided in Table 33 of DataSheet
	//T = val/128 -273.15 -- ans in Celcius
	float tempC = (float)rawTemp/128.0 - 273.15;

	return tempC;
}


float ENS220_readPressure_poll(void){
	uint8_t status = 0;
	int timeOut = 1000;
	status = ENS220_read8(ENS220_deviceStatReg);

	while ( !(status & 0x02) ){
		timeOut --;
		//poll until flag
		status = ENS220_read8(ENS220_deviceStatReg);

		if(timeOut <= 1){
			printf("Read Pressure Timed out");
			return -1;
		}
	}

	uint8_t pressureL = ENS220_read8(ENS220_pressureOutLReg);
	uint8_t pressureH = ENS220_read8(ENS220_pressureOutHReg);
	uint8_t pressureXL = ENS220_read8(ENS220_pressureOutXLReg);

	uint32_t rawPressure = (pressureH << 16) | (pressureL << 8) | pressureXL; //bit magic

	//conversion provided in Table 32 of DataSheet
	//P = val/64-- ans in pascals
	float pressure = (float)rawPressure/64.0;

	return pressure;
}

//This function is for verifying the ENS220 is connected and transmitting data
int ENS220_checkChipID( void )
{
	uint8_t chipIDL = 0;
	uint8_t chipIDH = 0;
	uint16_t chipIDRecieved = 0;

	chipIDL = ENS220_read8(ENS220_chipIDLReg);
	chipIDH = ENS220_read8(ENS220_chipIDHReg);

	chipIDRecieved = (chipIDH <<8) | chipIDL;

	if( chipIDRecieved == 0x0321 )
	{
		return 1;
	}	
	else if ( chipIDRecieved != 0 )
	{
		//doesn't match 0x0321, number got from pg 27 user Manual
	    printf("Unexpected ENS220 Chip ID: 0x%04X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int ENS220_startOneShot(void){

	//FIXME -- IDK
	ENS220_write8(ENS220_modeConfigReg, 0x81);

    return 0;
}

void ENS220_readAll(void){
    float temp, pressure = 0;

    //read pressure
    pressure = ENS220_readPressure_poll();

    // Read temperature
    temp = ENS220_readTemp_poll();
}
