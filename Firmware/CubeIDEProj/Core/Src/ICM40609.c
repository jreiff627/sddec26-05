#include "ICM40609.h"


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


void ICM40609_writeByte(uint8_t reg, uint8_t value)
{ //For writing 1 Byte to a register
    uint8_t buf = value;

    if(SPI_WriteBytes( reg, &buf, 1) != 0)
    {
        //printf("SPI Write Error at reg 0x%02X\n", reg);
    }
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
