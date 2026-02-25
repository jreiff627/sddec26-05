/*
 * INA219.h
 *
 *  Created on: Nov 9, 2025
 *      Author: Jessica
 */

#ifndef INA219_H_
#define INA219_H_
#include <stdint.h>
#include "stm32h7xx_hal.h"
extern I2C_HandleTypeDef hi2c3;

// Register addresses
#define INA219_configReg 0x00
#define INA219_shuntVoltageReg 0x01
#define INA219_busVoltageReg 0x02
#define INA219_powerReg 0x03
#define INA219_currentReg 0x04
#define INA219_calibrationReg 0x05

#define INA219_I2C_Addr 0x40

#define I_LSB 0.000977
#define INA219_cal 0x20C4
#define r_shunt 0.005
#define v_shunt 0.160
#define p_shunt 5.12
#define P_LSB (I_LSB * 20)


// Function declarations
uint16_t INA219_readRegister(uint8_t reg);
void INA219_writeRegister16(uint8_t reg, uint16_t value);
int INA219_init(void);
void INA219_readAll(void);

float INA219_readPower(void);
float INA219_readCurrent(void);
float INA219_readShuntVoltage(void);
float INA219_readBusVoltage(void);

int I2C3_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int I2C3_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);

#endif /* INA219_H_ */
