#ifndef DPS368_H_
#define DPS368_H_

#include <stdint.h>
#include <stdio.h>
#include "stm32h7xx_hal.h"
extern I2C_HandleTypeDef hi2c2;

//registers that hold vals
#define PRS_MEAS_B2 0x00
#define PRS_MEAS_B1 0x01
#define PRS_MEAS_B0 0x02
#define TEMP_MEAS_B2 0x03
#define TEMP_MEAS_B1 0x04
#define TEMP_MEAS_B0 0x05

//config registers
#define PRS_CONFIG 0x06
#define TEMP_CONFIG 0x07
#define MEAS_CONFIG 0x08
#define CONFIG_REG 0x09
#define RESET_REG 0x0C
#define DPS368_CHIPID 0x0D

//calibration coefficient start, goes 18 Bytes after too
#define COEF0 0x10

//Value from Table 9 with 8 OSR
#define DPS368_SCALE_FACTOR 7864320.0f

#define DPS368_I2C_ADDR	0x77 //or 0x76 if SDO pulled GND -- Check with HW

//Init Functions
int DPS368_checkChipID(void);
int DPS368_softReset(void);
int DPS368_PRSConfig(void);
int DPS368_TempConfig(void);
int DPS368_init(void);
int calibrationCoefficients(void);
int DPS368_startMeasurement(void);

//Data Reading Functions
int DPS368_compute(float *temperature, float *pressure);

//I2C functions
int DPS368_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int DPS368_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
void DPS368_write8(uint8_t reg, uint8_t value);
uint8_t DPS368_read8(uint8_t reg);

#endif /*DPS368_H_*/
