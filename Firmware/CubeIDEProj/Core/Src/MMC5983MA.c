#include <stdio.h>
#include <stdint.h>
#include "MMC5983MA.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

//------------------------- Init FUNCTIONS -------------------------

int MMC5983MA_init(void)
{
    if (MMC5983MA_checkChipID() != 1) return -1;

	HAL_Delay(10);

    if (MMC5983MA_SoftReset() != 0) return -1;

	HAL_Delay(10);

    if (MMC5983MA_checkChipID() != 1) return -1;

	HAL_Delay(10);

    if (MMC5983MA_Config() != 0) return -1;

	return 0;
}

//This function is for verifying the Mag is connected and transmitting data
int MMC5983MA_checkChipID( void )
{
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = MMC5983MA_read8( MMC5983MA_CHIPID ) & 0xFF;

	if( chipIDRecieved == 0x30 )
    {
        return 1;
    }
    else if( chipIDRecieved != 0 )
    {
		//doesn't match 0x30, number got from pg 16 user Manual
	    printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int MMC5983MA_SoftReset(void)
{
	//Set bit 7 of CTRL1 Reg to 1 wait 10ms
	uint8_t buffer = 0;
	buffer = MMC5983MA_read8(MMC5983MA_CTRL1) & 0xFF;

	buffer |= 0x80;

	MMC5983MA_write8(MMC5983MA_CTRL1, buffer);

	HAL_Delay(20);

	return 0;
}

int MMC5983MA_Config(void)
{
	//1000Hz Freq, Continuous Mode, 75 periodic sets per measurement
	MMC5983MA_write8(MMC5983MA_CTRL2, 0x2F);

	HAL_Delay(20);

	return 0;
}

int MMC5983MA_startMeas(void)
{
	uint8_t buffer = 0;
	buffer = MMC5983MA_read8(MMC5983MA_CTRL0) & 0xFF;

	buffer |= 0x01;

	MMC5983MA_write8(MMC5983MA_CTRL0, buffer);

	HAL_Delay(20);

	int timeout = 0;

	while(timeout < 2000)
	{
		if(MMC5983MA_read8(MMC5983MA_STATUS) & 0x01)
		{
			return 0;
		}
	}

	return -1;
}

//------------------------- Data Reading Functions -------------------------
int MMC5983MA_ReadXYZ(int32_t *x, int32_t *y, int32_t *z)
{
    uint8_t buffer[7];

    // Read X0, X1, Y0, Y1, Z0, Z1, XYZ2
    if (MMC5983MA_ReadBytes(MMC5983MA_I2C_ADDR, XOUT_MSB, buffer, 7) != 0)
    {
        printf("XYZ Read Error\n");
        return -1;
    }

    // Raw assembly (18-bit unsigned)
    int32_t x_raw = ((int32_t)buffer[0] << 10) |
                    ((int32_t)buffer[1] << 2)  |
                    ((buffer[6] >> 6) & 0x03);

    int32_t y_raw = ((int32_t)buffer[2] << 10) |
                    ((int32_t)buffer[3] << 2)  |
                    ((buffer[6] >> 4) & 0x03);

    int32_t z_raw = ((int32_t)buffer[4] << 10) |
                    ((int32_t)buffer[5] << 2)  |
                    ((buffer[6] >> 2) & 0x03);

    // Datasheet says output is unsigned with midpoint offset
    x_raw -= 131072;
    y_raw -= 131072;
    z_raw -= 131072;

    *x = x_raw;
    *y = y_raw;
    *z = z_raw;

    return 0;
}

float MMC5983MA_RawToGauss(int32_t raw)
{
    return (float)raw / 16384.0f;
}

float MMC5983MA_RawTo_uT(int32_t raw)
{
    return ((float)raw / 16384.0f) * 100.0f;
}

int MMC5983MA_ReadXYZ_uT(float *x, float *y, float *z)
{
    int32_t x_raw, y_raw, z_raw;

    if (MMC5983MA_ReadXYZ(&x_raw, &y_raw, &z_raw) != 0)
        return -1;

    *x = (float)x_raw / 16384.0f * 100.0f;
    *y = (float)y_raw / 16384.0f * 100.0f;
    *z = (float)z_raw / 16384.0f * 100.0f;

    return 0;
}

float MMC5983MA_getHeading( void )
{
	  float x,y,z, magnitude, heading;
	  if (MMC5983MA_ReadXYZ_uT( &x,  &y,  &z) != 0)
	  {
		  return -1;
	  }

	   magnitude = sqrtf(x*x + y*y + z*z);
	   heading = atan2f(y, x) * (180.0f / M_PI);

	  if (heading < 0)
	      heading += 360.0f;

	  return heading;
}
//------------------------- I2C FUNCTIONS -------------------------

int MMC5983MA_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c4, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                         pData, size, HAL_30S_DELAY) == HAL_OK)
        return 0;
    return -1;
}

int MMC5983MA_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c4, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                          pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    return -1;
}

void MMC5983MA_write8(uint8_t reg, uint8_t value)
{
    if (MMC5983MA_WriteBytes(MMC5983MA_I2C_ADDR, reg, &value, 1) != 0) {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

uint8_t MMC5983MA_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (MMC5983MA_ReadBytes(MMC5983MA_I2C_ADDR, reg, &val, 1) != 0) {
        printf("I2C Read Error at reg 0x%02X\n", reg);
    }
    return val;
}
