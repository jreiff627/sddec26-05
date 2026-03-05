#include "ICM40609.h"


int ICM40609_Init(void)
{ //Initialize sequence for ICM

	//check Chip ID to verify connectivity
	 if (ICM40609_checkChipID() != 0)
	        return -1;

	 HAL_Delay(10);

	 //Soft Reset the device
	 if (ICM40609_softReset() != 0)
	        return -1;

	 HAL_Delay(10);

	//check Chip ID again to verify device is back on
	 if (ICM40609_checkChipID() != 0)
			return -1;

	 HAL_Delay(10);

	 if(ICM40609_deviceConfig() != 0)
		 return -1;

	 HAL_Delay(10);

	 if(ICM40609_accelConfig() != 0)
		 return -1;

	 HAL_Delay(10);

	 if(ICM40609_gyroConfig() != 0)
		 return -1;


	 return 0;

}

int ICM40609_checkChipID(void)
{	//This function is for verifying the IMU is connected and transmitting data
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = ICM40609_readByte(ICM40609_CHIP_ID) & 0xFF;

	if(chipIDRecieved != 0x3B)
	{	//doesn't match 0x3B, number got from pg 72 user Manual
	    //printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int ICM40609_softReset(void)
{
    uint8_t reset_cmd = 0x01;  // Bit0 = soft reset

    if (ICM40609_writeByte(DEVICE_CONFIG, &reset_cmd) != 0)
        return -1;

    HAL_Delay(50); //at least 45ms for gyro

	return 0;
}

int ICM40609_deviceConfig(void)
{
	uint8_t deviceConfig = 0;

	//Enable Test Mode and Select PLL CLK
	deviceConfig = ICM40609_readByte(INTF_CONFIG1) & 0x34;
	deviceConfig |= 0x49;

    if (ICM40609_writeByte(INTF_CONFIG1, &deviceConfig) != 0)
        return -1;

    //set sensors in low noise mode
	deviceConfig = ICM40609_readByte(PWR_MGMT0) & 0xC0;

	deviceConfig |= 0x0F;

    if (ICM40609_writeByte(PWR_MGMT0, &deviceConfig) != 0)
        return -1;

    HAL_Delay(50); //at least 45ms for gyro

	return 0;
}

int ICM40609_accelConfig(void)
{
	uint8_t accelConfig = 0;

	//32g and 32kHz
	accelConfig = ICM40609_readByte(ACC_CONFIG0) & 0x10;
	accelConfig |= 0x01;

    if (ICM40609_writeByte(ACC_CONFIG0, &accelConfig) != 0)
        return -1;

    return 0;
}

int ICM40609_gyroConfig(void)
{
	uint8_t gyroConfig = 0;

	//2000dps and  32kHz
	gyroConfig = ICM40609_readByte(GYR_CONFIG0) & 0x10;
	gyroConfig |= 0x01;

    if (ICM40609_writeByte(GYR_CONFIG0, &gyroConfig) != 0)
        return -1;

    return 0;
}



int ICM40609_writeByte(uint8_t reg, uint8_t* value)
{ //For writing 1 Byte to a register

    if(SPI_WriteBytes( reg, value, 1) != 0)
    {
        //printf("SPI Write Error at reg 0x%02X\n", reg);
    	return -1;
    }

    return 0;
}

uint8_t ICM40609_readByte(uint8_t reg)
{    // Read 1 byte from a register
    uint8_t buf;
    if(SPI_ReadBytes( reg, &buf, 1) != 0)
    { 	//error
        return 0;
    }

    return buf;
}


int SPI_WriteBytes(uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (size > SPI_MAX_BUFFER)
        return -1;

    uint8_t txBuf[SPI_MAX_BUFFER + 1];

    txBuf[0] = regAddr & 0x7F;   // Write Operation has MSB = 0

    for (uint16_t i = 0; i < size; i++)
    {
        txBuf[i + 1] = pData[i];
    }

    SPI4_CS_LOW();

    HAL_StatusTypeDef status = HAL_SPI_Transmit(&hspi4, txBuf, size + 1, HAL_MAX_DELAY);

    SPI4_CS_HIGH();

    if (status == HAL_OK)
        return 0;
    else
        return -1;
}


int SPI_ReadBytes(uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (size > SPI_MAX_BUFFER)
        return -1;

    uint8_t txBuf[SPI_MAX_BUFFER + 1];
    uint8_t rxBuf[SPI_MAX_BUFFER + 1];

    txBuf[0] = regAddr | 0x80; //read mode with MSB = 1

    for (uint16_t i = 0; i < size; i++)
    {
        txBuf[i + 1] = 0x00;
    }

    SPI4_CS_LOW();

    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&hspi4, txBuf, rxBuf, size + 1, HAL_MAX_DELAY);

    SPI4_CS_HIGH();

    if (status != HAL_OK)
        return -1;

    //first byte dummy data?
    for (uint16_t i = 0; i < size; i++)
    {
        pData[i] = rxBuf[i + 1];
    }

    return 0;
}
