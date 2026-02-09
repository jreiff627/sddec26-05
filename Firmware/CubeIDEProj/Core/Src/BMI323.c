#include <stdio.h>
#include <stdint.h>
#include "BMI323.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

extern I2C_HandleTypeDef hi2c1;

int BMI323_fullConfig(void){
	//check connection
	HAL_Delay(50);
    if (BMI323_checkChipID() != 0){
    	HAL_Delay(50);

        if (BMI323_checkChipID() != 0) return -1;

    }

	//soft reset
    if (BMI323_softReset() != 0) return -1;

    if (BMI323_enableFeatEngine() != 0) return -1;
	HAL_Delay(50);

	//config sensors at 200
    BMI323_accelConfig(200);

    BMI323_gyroConfig(200);

	HAL_Delay(50);

	//self cal
    if (BMI323_selfCal() != 0) return -1;

	HAL_Delay(50);

	//self test
    if (BMI323_selfTest() != 0) return -1;

	//config sensors at 400
    BMI323_accelConfig(400);
    BMI323_gyroConfig(400);
	HAL_Delay(50);

    return 0;
}

void BMI323_readAll(void)
{
    float ax, ay, az;
    float gx, gy, gz;
    float temp;

    // Read accelerometer
    ax = BMI323_accelRead(AXIS_X);
    ay = BMI323_accelRead(AXIS_Y);
    az = BMI323_accelRead(AXIS_Z);

    // Read gyroscope
    gx = BMI323_gyroRead(AXIS_X);
    gy = BMI323_gyroRead(AXIS_Y);
    gz = BMI323_gyroRead(AXIS_Z);

    // Read temperature
    temp = BMI323_tempRead();

    // Print values
    printf("Accel [m/s^2] -> X: %.2f  Y: %.2f  Z: %.2f\n", ax, ay, az);
    printf("Gyro  [deg/s] -> X: %.2f  Y: %.2f  Z: %.2f\n", gx, gy, gz);
    printf("Temp  [C]     -> %.2f\n\n", temp);
}

int I2C_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
    if (HAL_I2C_Mem_Read(&hi2c1, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

int I2C_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
    if (HAL_I2C_Mem_Write(&hi2c1, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

uint16_t BMI323_readRegister(uint8_t reg)
{
    uint8_t buf[4] = {0};

    // Read 4 bytes from the sensor (2 dummy and 2 data)
    if(I2C_ReadBytes(BMI323_I2C_Addr, reg, buf, 4) != 0){
        printf("I2C Read Error at reg 0x%02X\n", reg);
        return 0;
    }

    // Combine MSB & LSB -- BMI is little Endian
	int16_t value = (int16_t)(((uint16_t)buf[3] << 8) | buf[2]);
    return value;
}


void BMI323_writeRegister16(uint8_t reg, uint16_t value)
{
    uint8_t buf[2];

	buf[0] = value & 0xFF;         // LSB
    buf[1] = (value >> 8) & 0xFF;  // MSB


    if(I2C_WriteBytes(BMI323_I2C_Addr, reg, buf, 2) != 0){
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

int BMI323_checkChipID(void){
//This function is for verifying the BMI is connected and transmitting data
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = BMI323_readRegister(BMI323_ChipIDReg) & 0xFF;

	if(chipIDRecieved != 0x43){
		//doesn't match 0x43, number got from pg 64 user Manual
	    printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int BMI323_softReset(void){
	//Function for soft reseting the BMI -- pg. 59 of User Manual
	uint8_t status = 0;
	int timeOut = 1000;
	status = BMI323_readRegister(BMI323_StatusReg) & 0xFF;

	BMI323_writeRegister16(BMI323_CMDReg, 0xDEAF);
	HAL_Delay(100);

	while(timeOut){
		timeOut--;
		status = BMI323_readRegister(BMI323_StatusReg) & 0xFF;

		if (status == 0x01){
			return 0;
		}

		if(timeOut <= 1){
			printf("Soft Reset Timed out\n");
			return -1;
		}
	}
	return 0;
}

int BMI323_enableFeatEngine(void){
	//pg 29 of the data sheet
	BMI323_writeRegister16(BMI323_FeatI02, 0x012C);
	HAL_Delay(100);

	BMI323_writeRegister16(BMI323_FeatStat, 0x0001);
	HAL_Delay(100);

	BMI323_writeRegister16(BMI323_FeatCtrl, 0x0001);
	HAL_Delay(100);

	return 0;
}


int BMI323_accelConfig(int speed){
	uint16_t regVal;
	uint16_t config = (speed > 200) ? 0x73AA : 0x73A8;


	regVal = BMI323_readRegister(BMI323_AccelConfigReg);

	//bit mask, preserve  bit 15 & bit 11 -- pg 89 of user manual
	regVal &= 0x8800;

	//set config
	regVal |= config;

	BMI323_writeRegister16(BMI323_AccelConfigReg, regVal);

	HAL_Delay(100);
	//Disable alt config
	BMI323_writeRegister16(0x28, 0x000);

	return 0;
}

int BMI323_gyroConfig(int speed){
	uint16_t regVal;
	uint16_t config = (speed > 200) ? 0x734A : 0x7348;

	regVal = BMI323_readRegister(BMI323_GyroConfigReg);

	//bit mask, preserve  bit 15 & bit 11 -- pg 91 of user manual
	regVal &= 0x8800;

	//set config
	regVal |= config;

	BMI323_writeRegister16(BMI323_GyroConfigReg, regVal);
	HAL_Delay(100);
	//Disable alt config
	BMI323_writeRegister16(0x29, 0x000);


	return 0;
}


int BMI323_selfTest(void){
	BMI323_writeRegister16(BMI323_CMDReg, 0x0100);
	HAL_Delay(300);

	uint16_t status = 0;
	int timeOut = 1000;

	while(timeOut){
		timeOut--;
		status = BMI323_readRegister(BMI323_FeatI0Reg) & 0xFFFF;

		if ((status & 0x1800) == 0x1800){
			printf("Self Test Busy out\n");
			continue;
		}

		if ((status & 0x1800) == 0x0000){
			printf("Self Test Ready out\n");
			break;
		}

		HAL_Delay(20);

		if(timeOut <= 1){
			printf("Self Test Timed out\n");
			return -1;
		}
	}

	HAL_Delay(100);

	//check success of self Test, bit 6
	if ((status & 0x0040) == 0x40){
		return 0;
	}

	printf("Self Test Unsuccessful\n");

	return -1;
}


int BMI323_selfCal(void){

	uint16_t status0 = 0;
	int timeOut = 1000;

	//Wait until Self Cal can be run
	while(timeOut){
		timeOut--;
		status0 = BMI323_readRegister(BMI323_FeatI0Reg) & 0xF;

		if (status0 == 0x01){
			printf("Status is good 0\n");
			break;
		}
		HAL_Delay(20);

		if(timeOut <= 1){
			printf("Prereq for Self Calibration Timed out\n");
			return -1;
		}
	}

	//Start Self Calibration
	BMI323_writeRegister16(BMI323_CMDReg, 0x101);
	timeOut = 1000;
	HAL_Delay(300);

	while(timeOut){
		timeOut--;
		status0 = BMI323_readRegister(BMI323_FeatI0Reg) & 0xFFFF;

		if ((status0 & 0x0010) == 0x0010){
			printf("Self Calibration is complete out\n");
			break;
		}

		if ((status0 & 0x1800) == 0x1800){
			printf("Self Calibration is running out\n");
			break;
		}

		HAL_Delay(20);

		if(timeOut <= 1){
			printf("Self Calibration Timed out\n");
			return -1;
		}
	}

	//check success of self Cal, bit 5
	if ((status0 & 0x0020) == 0x20){
		return 0;
	}

	printf("Self Calibration Unsuccessful\n");

	return -1;
}


float BMI323_gyroRead(axis_t axis){
	int16_t data = 0;
	int16_t status = 0;
	int8_t reg = 0;
	int timer = 10000;

	switch(axis) {
		case AXIS_X: reg = 0x06; break;
		case AXIS_Y: reg = 0x07; break;
		case AXIS_Z: reg = 0x08; break;
	}


	//check that data is ready
	while(1){
		timer--;
		status = BMI323_readRegister(BMI323_StatusReg);

		if((status & 0x40) == 0x40){
			break;
		}

		if(timer <= 1){
			printf("Gyro Read Timed Out\n");
			return -1;
		}
	}

	data = BMI323_readRegister(reg);

	return BMI323_gyroConvert(data);
}

float BMI323_accelRead(axis_t axis){
	int16_t data = 0;
	int16_t status = 0;
	int8_t reg = 0;
	int timer = 10000;

	switch(axis) {
		case AXIS_X: reg = 0x03; break;
		case AXIS_Y: reg = 0x04; break;
		case AXIS_Z: reg = 0x05; break;
	}

	//check that data is ready
	while(1){
		timer--;
		status = BMI323_readRegister(BMI323_StatusReg);

		if((status & 0x80) == 0x80){
			break;
		}

		if(timer <= 1){
			printf("Accel Read Timed Out\n");
			return -1;
		}
	}

	data = BMI323_readRegister(reg);

	return BMI323_accelConvert(data);
}

float BMI323_tempRead(void){
	int timer = 1000;
	int16_t status = 0;
	int16_t data = 0;

	//check that data is ready
	while(1){
		timer--;
		status = BMI323_readRegister(BMI323_StatusReg);

		if((status & 0x20) == 0x20){
			break;
		}

		if(timer <= 1){
			printf("Temp Read Timed Out\n");
			return -1;
		}
	}

	data = BMI323_readRegister(0x09);

	return BMI323_tempConvert(data);
}

float BMI323_gyroConvert(uint16_t rawData){
	return ((float)rawData * 2000.0f/32768.0f);
}

float BMI323_accelConvert(uint16_t rawData){
	return ((float)rawData * 8.0f/32768.0f * 9.80655);
}

float BMI323_tempConvert(int16_t rawData){
	return ((float)rawData/512.0f+ 23.0f);
}
