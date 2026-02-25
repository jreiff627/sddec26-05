/*
 * BMI323.h
 *
 *  Created on: Nov 8, 2025
 *      Author: Jessica
 */

#ifndef BMI323_H_
#define BMI323_H_

#include <stdint.h>
#include "stm32h7xx_hal.h"
extern I2C_HandleTypeDef hi2c1;

// Register addresses
#define BMI323_ChipIDReg      0x00
#define BMI323_StatusReg      0x02
#define BMI323_FeatI0Reg      0x11
#define BMI323_FeatI02		  0x12
#define BMI323_FeatStat		  0x14
#define BMI323_FeatCtrl		  0x40

#define BMI323_AccelConfigReg 0x20
#define BMI323_GyroConfigReg  0x21
#define BMI323_CMDReg         0x7E

#define BMI323_I2C_Addr 	  0x68

typedef enum { AXIS_X, AXIS_Y, AXIS_Z } axis_t;

// Function declarations
uint16_t BMI323_readRegister(uint8_t reg);
void BMI323_writeRegister16(uint8_t reg, uint16_t value);

int BMI323_fullConfig(void);
void BMI323_readAll(void);

int BMI323_checkChipID(void);
int BMI323_softReset(void);
int BMI323_enableFeatEngine(void);
int BMI323_accelConfig(int speed);
int BMI323_gyroConfig(int speed);
int BMI323_selfTest(void);
int BMI323_selfCal(void);


float BMI323_gyroRead(axis_t axis);
float BMI323_accelRead(axis_t axis);
float BMI323_tempRead(void);

float BMI323_gyroConvert(uint16_t rawData);
float BMI323_accelConvert(uint16_t rawData);
float BMI323_tempConvert(int16_t rawData);

#endif /* BMI323_H_ */
