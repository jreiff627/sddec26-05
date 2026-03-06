#include "ICM40609.h"

//----------------------------------  INIT Functions  ----------------------------------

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

	 HAL_Delay(10);

	 if(ICM40609_fifoConfig() != 0)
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

int ICM40609_fifoConfig(void)
{
	uint8_t fifoConfig = 0;

	//Set FIFO packets to include temp, gyro, and accel
	fifoConfig = ICM40609_readByte(FIFO_CONFIG1) & 0xF4;
	fifoConfig |= 0x0B;

    if (ICM40609_writeByte(FIFO_CONFIG1, &fifoConfig) != 0)
        return -1;

	 HAL_Delay(10);

    //enable SPI, and put FIFO stuff in little Endian
	fifoConfig = ICM40609_readByte(INTF_CONFIG0) & 0x0C;
	fifoConfig |= 0x43;

    if (ICM40609_writeByte(INTF_CONFIG0, &fifoConfig) != 0)
        return -1;

	 HAL_Delay(10);

    //enable FIFO
    fifoConfig = ICM40609_readByte(FIFO_CONFIG) & 0x3F;
	fifoConfig |= 0x40;

    if (ICM40609_writeByte(FIFO_CONFIG, &fifoConfig) != 0)
        return -1;

    return 0;
}


//----------------------------------  SPI Functions  ----------------------------------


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

//----------------------------------  DATA PARSING  ----------------------------------

uint16_t ICM40609_getFIFOCount(void)
{
    uint8_t buf[2];

    if(SPI_ReadBytes(FIFO_COUNTH, buf, 2) != 0)
        return 0;

    return ((uint16_t)buf[0] << 8) | buf[1];
}

int ICM40609_readFIFO(uint8_t *buffer, uint16_t length)
{
    if(SPI_ReadBytes(FIFO_DATA, buffer, length) != 0)
        return -1;

    return 0;
}

void IMU_ReadData(int16_t *imuData)
{
    uint16_t fifoCount = ICM40609_getFIFOCount();

    if(fifoCount < FIFO_PACKET_SIZE)
        return;

    uint8_t packet[FIFO_PACKET_SIZE];

    if(ICM40609_readFIFO(packet, FIFO_PACKET_SIZE) != 0)
        return;

    ICM40609_parsePacket(packet, imuData);
}

void ICM40609_parsePacket(uint8_t *buf, int16_t *data)
{
    data[0] = (int16_t)((buf[1] << 8) | buf[2]);   // ax
    data[1] = (int16_t)((buf[3] << 8) | buf[4]);   // ay
    data[2] = (int16_t)((buf[5] << 8) | buf[6]);   // az

    data[3] = (int16_t)((buf[7] << 8) | buf[8]);   // gx
    data[4] = (int16_t)((buf[9] << 8) | buf[10]);  // gy
    data[5] = (int16_t)((buf[11] << 8) | buf[12]); // gz

    data[6] = (int16_t)((buf[13] << 8) | buf[14]); // temp
}
