#include "ICM40609.h"

// global variables
int16_t imu_data[7];  // [ax ay az gx gy gz temp]
gyro_freq_type gyro_freq;

//----------------------------------  INIT Functions  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: ICM40609_Init
///
/// Description:Initializes the ICM40609 IMU by checking chip ID, performing
/// a soft reset, configuring device, accelerometer, gyro, and FIFO settings.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_Init(void)
{
	//check Chip ID to verify connectivity
	 if ( ICM40609_checkChipID() != 1 )
	        return -1;

	 HAL_Delay(10);

	 //Soft Reset the device
	 if (ICM40609_softReset() != 0)
	        return -1;

	 HAL_Delay(10);

	//check Chip ID again to verify device is back on
	 if ( ICM40609_checkChipID() != 1 )
			return -1;

	 HAL_Delay(10);

	 if(ICM40609_deviceConfig() != 0)
		 return -1;

	 HAL_Delay(10);

	 if(ICM40609_accelConfig() != 0)
		 return -1;

	 HAL_Delay(10);
		 return -1;

	 // gyro update frequency
	 gyro_freq = UPDATE2000; // 2000 dps 32kHZ

	 if(ICM40609_gyroConfig() != 0)
        return -1;

	 //HAL_Delay(10);

	 //if(ICM40609_fifoConfig() != 0)
		 //return -1;

	 return 0;

}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_checkChipID
///
/// Description:Verifies that the ICM40609 IMU is connected and
/// responding by reading the CHIP_ID register.
///
/// Inputs:
/// None
///
/// Outputs:
///  1 if chip ID matches expected value
/// -1 if chip ID returns and unexpected value
///  0 if no value was received
///
///////////////////////////////////////////////////////////////
int ICM40609_checkChipID(void)
{
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = ICM40609_readByte(ICM40609_CHIP_ID) & 0xFF;

	if(chipIDRecieved == 0x3B)
    {
        return 1;
    }
    else if (chipIDRecieved != 0)
	{	
        //doesn't match 0x3B, number got from pg 72 user Manual
	    //printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int ICM40609_checkConnectivity(void)
{
	#define TEST_SIZE 8
	uint8_t txBuf[TEST_SIZE] = {ICM40609_CHIP_ID | 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
	uint8_t rxBuf[TEST_SIZE] = {0};

    SPI4_CS_LOW();
    HAL_Delay(1);

    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&hspi4, txBuf, rxBuf, TEST_SIZE, 100);

    HAL_Delay(1);
    SPI4_CS_HIGH();

    if (status != HAL_OK)
    {
        //printf("SPI transaction failed!\r\n");
        return -1;
    }

    if (rxBuf[1] == 0x3B)
    {
        //printf("ICM40609 found! WHO_AM_I = 0x%02X\r\n", rxBuf[1]);
        return 0;
    }
    else
    {
        //printf("Wrong WHO_AM_I: 0x%02X (expected 0x3B)\r\n", rxBuf[1]);
        return -1;
    }
}

void SPI_LoopbackTest(void)
{
    uint8_t txBuf[8] = {0xA5, 0x5A, 0xDE, 0xAD, 0x00, 0x00, 0x00, 0x00};
    uint8_t rxBuf[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};

    SPI4_CS_LOW();
    HAL_Delay(1);
    HAL_SPI_TransmitReceive(&hspi4, txBuf, rxBuf, 8, 100);
    HAL_Delay(1);
    SPI4_CS_HIGH();

    if(memcmp(txBuf, rxBuf, 4) == 0){

    }
    else{

    }
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_softReset
///
/// Description:Performs a soft reset of the IMU by
/// writing to the DEVICE_CONFIG register.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_softReset(void)
{
    uint8_t reset_cmd = 0x01;  // Bit0 = soft reset

    if (ICM40609_writeByte(DEVICE_CONFIG, &reset_cmd) != 0)
        return -1;

    HAL_Delay(50); //at least 45ms for gyro

	return 0;
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_deviceConfig
///
/// Description: Configures device settings such as
/// PLL clock, test mode, and low noise mode.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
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

    HAL_Delay(90); //at least 45ms for gyro

	return 0;
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_accelConfig
///
/// Description: Configures accelerometer range and sample rate
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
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

///////////////////////////////////////////////////////////////
/// Function: ICM40609_gyroConfig
///
/// Description: Configures gyroscope range and sample rate
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_gyroConfig(void)
{
	uint8_t gyroConfig = 0;

	// default 2000dps and 32kHz
	gyroConfig = ICM40609_readByte(GYR_CONFIG0) & gyro_freq;
	gyroConfig |= 0x01;

    if (ICM40609_writeByte(GYR_CONFIG0, &gyroConfig) != 0)
        return -1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_fifoConfig
///
/// Description:Configures FIFO to include temperature, gyro, and accel
/// data, enables SPI, sets little-endian mode, and enables FIFO.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_fifoConfig(void)
{
	//FIXME Commented out to disable FIFO
	uint8_t fifoConfig = 0x00;

	//Set FIFO packets to include temp, gyro, and accel
	//fifoConfig = ICM40609_readByte(FIFO_CONFIG1) & 0xF4;
	//fifoConfig |= 0x0B;

    if (ICM40609_writeByte(FIFO_CONFIG1, &fifoConfig) != 0)
        return -1;

	 HAL_Delay(10);

    //enable SPI, and put FIFO stuff in little Endian
	//fifoConfig = ICM40609_readByte(INTF_CONFIG0) & 0x0C;
	//fifoConfig |= 0x43;

    if (ICM40609_writeByte(INTF_CONFIG0, &fifoConfig) != 0)
        return -1;

	 HAL_Delay(10);

    //enable FIFO
    //fifoConfig = ICM40609_readByte(FIFO_CONFIG) & 0x3F;
	//fifoConfig |= 0x40;

    if (ICM40609_writeByte(FIFO_CONFIG, &fifoConfig) != 0)
        return -1;

    return 0;
}


//----------------------------------  SPI Functions  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: ICM40609_writeByte
///
/// Description: Writes a single byte to a register via SPI
///
/// Inputs:
/// reg   - Register address
/// value - Pointer to byte value to write
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_writeByte(uint8_t reg, uint8_t* value)
{ //For writing 1 Byte to a register

    if(SPI_WriteBytes( reg, value, 1) != 0)
    {
        //printf("SPI Write Error at reg 0x%02X\n", reg);
    	return -1;
    }

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_readByte
///
/// Description: Reads a single byte from a register via SPI
///
/// Inputs:
/// reg - Register address
///
/// Outputs:
/// Value read from the register
///
///////////////////////////////////////////////////////////////
uint8_t ICM40609_readByte(uint8_t reg)
{    // Read 1 byte from a register
    uint8_t buf;
    if(SPI_ReadBytes( reg, &buf, 1) != 0)
    { 	//error
        return 0;
    }

    return buf;
}

///////////////////////////////////////////////////////////////
/// Function: SPI_WriteBytes
///
/// Description: Writes multiple bytes to SPI device starting at regAddr
///
/// Inputs:
/// regAddr - Starting register address
/// pData   - Pointer to data to write
/// size    - Number of bytes to write
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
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

///////////////////////////////////////////////////////////////
/// Function: SPI_ReadBytes
///
/// Description: Reads multiple bytes from SPI device starting at regAddr
///
/// Inputs:
/// regAddr - Starting register address
/// pData   - Pointer to buffer to store read data
/// size    - Number of bytes to read
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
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

    HAL_StatusTypeDef status = HAL_SPI_TransmitReceive(&hspi4, txBuf, rxBuf, size + 1, HAL_30S_DELAY);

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

///////////////////////////////////////////////////////////////
/// Function: ICM40609_getFIFOCount
///
/// Description: Returns the number of bytes currently in the FIFO
///
/// Inputs:
/// None
///
/// Outputs:
/// FIFO byte count
///
///////////////////////////////////////////////////////////////
uint16_t ICM40609_getFIFOCount(void)
{
    uint8_t buf[2];

    if(SPI_ReadBytes(FIFO_COUNTH, buf, 2) != 0)
        return 0;

    return ((uint16_t)buf[0] << 8) | buf[1];
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_readFIFO
///
/// Description: Reads bytes from FIFO into provided buffer
///
/// Inputs:
/// buffer - Pointer to store FIFO data
/// length - Number of bytes to read
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int ICM40609_readFIFO(uint8_t *buffer, uint16_t length)
{
    if(SPI_ReadBytes(FIFO_DATA, buffer, length) != 0)
        return -1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: IMU_ReadData
///
/// Description: Reads one FIFO packet and parses accelerometer,
///  gyro, and temperature data into imuData array.
///
/// Inputs:
/// imuData - Pointer to int16_t array of size 7
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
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

///////////////////////////////////////////////////////////////
/// Function: IMU_ReadDataDirect
///
/// Description: Reads latest accel, gyro, and temp data
/// directly from registers, bypassing FIFO
///
/// Inputs:
/// imuData - Pointer to int16_t array of size 7
///
/// Outputs:
/// None
///////////////////////////////////////////////////////////////
void IMU_ReadDataDirect(int16_t *imuData)
{
    uint8_t buf[14];

    // Register sequence TEMP, AX, AY, AZ, GX, GY, GZ
    if(SPI_ReadBytes(TEMP_DATA1, buf, 14) != 0)
        return;

    imuData[6] = (int16_t)((uint16_t)(buf[0] << 8) | buf[1]);   // temp
    imuData[0] = (int16_t)((uint16_t)(buf[2] << 8) | buf[3]);   // ax
    imuData[1] = (int16_t)((uint16_t)(buf[4] << 8) | buf[5]);   // ay
    imuData[2] = (int16_t)((uint16_t)(buf[6] << 8) | buf[7]);   // az
    imuData[3] = (int16_t)((uint16_t)(buf[8] << 8) | buf[9]);   // gx
    imuData[4] = (int16_t)((uint16_t)(buf[10] << 8) | buf[11]); // gy
    imuData[5] = (int16_t)((uint16_t)(buf[12] << 8) | buf[13]); // gz
}

void IMU_ScaleData(int16_t *rawData, float *scaledData)
{
    scaledData[0] = ((float)rawData[0] / ACCEL_SCALE) * 9.81f;  // ax m/s^2
    scaledData[1] = ((float)rawData[1] / ACCEL_SCALE) * 9.81f;  // ay m/s^2
    scaledData[2] = ((float)rawData[2] / ACCEL_SCALE) * 9.81f;  // az m/s^2
    scaledData[3] = (float)rawData[3] / GYRO_SCALE;             // gx dps
    scaledData[4] = (float)rawData[4] / GYRO_SCALE;             // gy dps
    scaledData[5] = (float)rawData[5] / GYRO_SCALE;             // gz dps
    scaledData[6] = ((float)rawData[6] / TEMP_SCALE) + TEMP_OFFSET; // Celcius
}

///////////////////////////////////////////////////////////////
/// Function: ICM40609_parsePacket
///
/// Description: Parses a FIFO packet into accelerometer,
/// gyro, and temperature int16_t values.
///
/// Inputs:
/// buf  - FIFO packet buffer
/// data - Pointer to array to store parsed values (size 7)
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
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

///////////////////////////////////////////////////////////////
/// Function: IMU_getGyroUpdateFrequency
///
/// Description: Get the current gyroscope update frequency
///
/// Inputs:
/// None
///
/// Outputs:
/// gyro_freq
///
///////////////////////////////////////////////////////////////

uint8_t IMU_getGyroUpdateFrequency( void )
{
	switch ( gyro_freq )
	{
		case UPDATE2000:
		{
			return 0;
		}
		case UPDATE1000:
		{
			return 1;
		}
		case UPDATE500:
		{
			return 2;
		}
		case UPDATE250:
		{
			return 3;
		}
		case UPDATE125:
		{
			return 4;
		}
		case UPDATE62:
		{
			return 5;
		}
		case UPDATE31:
		{
			return 6;
		}
		case UPDATE15:
		{
			return 7;
		}
		default:
		{
			return 0;
		}
	}
}

///////////////////////////////////////////////////////////////
/// Function: IMU_setGyroUpdateFrequency
///
/// Description: Set the current gyroscope update frequency
///
/// Inputs:
/// None
///
/// Outputs:
/// gyro_freq
///
///////////////////////////////////////////////////////////////

void IMU_setGyroUpdateFrequency( uint8_t new_gyro_freq )
{
	switch ( new_gyro_freq )
	{
		case 0:
		{
			gyro_freq = UPDATE2000;
		}
		case 1:
		{
			gyro_freq = UPDATE1000;
		}
		case 2:
		{
			gyro_freq =UPDATE500;
		}
		case 3:
		{
			gyro_freq = UPDATE250;
		}
		case 4:
		{
			gyro_freq = UPDATE125;
		}
		case 5:
		{
			gyro_freq = UPDATE62;
		}
		case 6:
		{
			gyro_freq = UPDATE31;
		}
		case 7:
		{
			gyro_freq = UPDATE15;
		}
		default:
		{
			gyro_freq = UPDATE2000;
		}
	}
}
