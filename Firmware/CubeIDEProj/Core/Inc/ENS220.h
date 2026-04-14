/*
 * ENS220.h
 *
 *  Created on: Dec 4, 2025
 *      Author: Jessica
 */

#ifndef INC_ENS220_H_
#define INC_ENS220_H_

#include <stdint.h>
#include "stm32h7xx_hal.h"
extern I2C_HandleTypeDef hi2c2;

#define ENS220_chipIDLReg             0x00
#define ENS220_chipIDHReg        	  0x01
#define ENS220_modeConfigReg          0x06
#define ENS220_measConfigReg		  0x07
#define ENS220_deviceStatReg		  0x14
#define ENS220_pressureOutLReg	      0x18
#define ENS220_pressureOutHReg	      0x19
#define ENS220_pressureOutXLReg	      0x17
#define ENS220_tempOutLReg	    	  0x1A
#define ENS220_tempOutHReg	   		  0x1B
#define ENS220_I2C_ADDR				  0x20

int ENS220_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int ENS220_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
void ENS220_write8(uint8_t reg, uint8_t value);
uint8_t ENS220_read8(uint8_t reg);

int ENS220_init(void);
int ENS220_softReset(void);
int ENS220_measConfig(void);
float ENS220_readTemp_poll(void);
float ENS220_readPressure_poll(void);
int ENS220_startOneShot(void);
int ENS220_checkChipID(void);

void ENS220_readAll(void);

#endif /* INC_ENS220_H_ */
