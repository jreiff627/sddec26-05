#ifndef QMC5883_H
#define QMC5883_H

#include <stdint.h>
#include <stdio.h>
#include "stm32h7xx_hal.h"
#include "main.h"
extern I2C_HandleTypeDef hi2c1;

#define QMC5883P_I2C_ADDR 0x2C

#define CHIP_ID 0x00
#define DATA_X_LSB 0x01
#define DATA_X_MSB 0x02
#define DATA_Y_LSB 0x03
#define DATA_Y_MSB 0x04
#define DATA_Z_LSB 0x05
#define DATA_Z_MSB 0x06
#define SIGN_REG 0x29
#define CONFIG_REG 0x0A
#define CONTROL_REG 0x0B
#define STATUS_REG 0x09

//Init Functions
int QMC5883P_checkChipID(void);
int QMC5883P_Init(void);

//I2C Functions
int I2C_ReadByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int I2C_WriteByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
uint8_t QMC5883P_readByte(uint8_t reg);
int16_t QMC5883P_CombineBytes(uint8_t LSB, uint8_t MSB);
int QMC5883P_writeByte(uint8_t reg, uint8_t value);

#endif //QMC5883_H
