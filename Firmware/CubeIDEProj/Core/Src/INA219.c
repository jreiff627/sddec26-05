#include <stdio.h>
#include <stdint.h>
#include "INA219.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

extern I2C_HandleTypeDef hi2c3;


uint16_t INA219_readRegister(uint8_t reg)
{
    uint8_t buf[2] = {0};

    // Read 2 bytes from the module
    if(I2C3_ReadBytes(INA219_I2C_Addr, reg, buf, 2) != 0)
    {
        printf("INA219 I2C Read Error at reg 0x%02X\n", reg);
        return 0;
    }

    // Combine MSB & LSB -- INA219 is Big Endian
	int16_t value = (int16_t)(((uint16_t)buf[0] << 8) | buf[1]);
    return value;
}


void INA219_writeRegister16(uint8_t reg, uint16_t value)
{
    uint8_t buf[2];

	buf[1] = value & 0xFF;         // LSB
    buf[0] = (value >> 8) & 0xFF;  // MSB


    if(I2C3_WriteBytes(INA219_I2C_Addr, reg, buf, 2) != 0)
    {
        printf("INA219 I2C Write Error at reg 0x%02X\n", reg);
    }
}


int INA219_init(void)
{

	//soft Reset
	INA219_writeRegister16(INA219_configReg, 0x8000);

	//delay 1ms
	HAL_Delay(20);

	//configuration
	int16_t status = 0;
	status = INA219_readRegister(INA219_configReg);

	//keep bit 14 and BADC3 (don't cares)
	status &= 0x4200;

	//set bits PG1, BADC 2, BADC1, SADC4, SADC3, SADC1, MODE 3, MODE 2, MODE 1
	//PG: gain = /4, +-160 mV
	//BADC: 12 bit, 532 us conversion time
	//SADC: 8, 4.26 ms conversion time
	//MODE: shunt and bus, continuously
	status |= 0x11DF;

	INA219_writeRegister16(INA219_configReg, status);

	//calibration Register
	INA219_writeRegister16(INA219_calibrationReg, INA219_cal);


	return 0;
}

void INA219_readAll(void)
{
	float busV   = INA219_readBusVoltage();
	float shuntV = INA219_readShuntVoltage();
	float current = INA219_readCurrent();
	float power   = INA219_readPower();

	printf("Bus = %.3f V  |  Shunt = %.3f mV  |  Current = %.3f A  |  Power = %.3f W\r\n", busV, shuntV, current, power);

}

float INA219_readBusVoltage(void)
{
    uint16_t value = INA219_readRegister(INA219_busVoltageReg);

	//remove 3 LSB
    value >>= 3;

	// convert 4mV to Volts
    return value * B_LSB;
}

float INA219_readShuntVoltage(void)
{
    int16_t value = (int16_t)INA219_readRegister(INA219_shuntVoltageReg);

	//convert uV to mV
    return value * S_LSB;
}

float INA219_readCurrent(void)
{
    int16_t value = (int16_t)INA219_readRegister(INA219_currentReg);

    return value * I_LSB;
}

float INA219_readPower(void)
{
    uint16_t value = (float)INA219_readRegister(INA219_powerReg);

    return value * P_LSB;
}

int I2C3_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c3, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

int I2C3_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c3, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}
