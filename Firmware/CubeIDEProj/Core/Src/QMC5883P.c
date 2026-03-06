#include "QMC5883P.h"



int QMC5883P_Init(void)
{ //Initialize sequence for Mag

	//check Chip ID to verify connectivity
	 if (QMC5883P_checkChipID() != 0)
	        return -1;

	 HAL_Delay(10);

	 //soft Reset
	if (QMC5883P_writeByte(CONTROL_REG, 0x80) != 0)
		return -1;

	 HAL_Delay(10);

	 //define the sign for the X,Y,Z axis
	if (QMC5883P_writeByte(SIGN_REG, 0x06) != 0)
		return -1;

	 HAL_Delay(10);

	 //field range 8 Gauss
	if (QMC5883P_writeByte(CONTROL_REG, 0x08) != 0)
		return -1;

	 HAL_Delay(10);

	//Continuous Mode
	if (QMC5883P_writeByte(CONFIG_REG, 0xC3) != 0)
		return -1;

	return 0;

}

int QMC5883P_checkChipID(void)
{	//This function is for verifying the Mag is connected and transmitting data
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = QMC5883P_readByte(CHIP_ID) & 0xFF;

	if(chipIDRecieved != 0x80)
	{	//doesn't match 0x80, number got from pg 14 user Manual
	    //printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

//--------------------- I2C Functions ---------------------

int I2C_ReadByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c1, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

int I2C_WriteByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c1, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    else
        return -1;
}

uint8_t QMC5883P_readByte(uint8_t reg)
{    // Read 1 byte from a register
    uint8_t buf;
    if(I2C_ReadByte(QMC5883P_I2C_ADDR, reg, &buf, 1) != 0){
        printf("I2C Read Error at reg 0x%02X\n", reg);
        return 0;
    }

    return buf;
}


int QMC5883P_writeByte(uint8_t reg, uint8_t value)
{ //For writing 1 Byte to a register
    uint8_t buf = value;

    if(I2C_WriteByte(QMC5883P_I2C_ADDR, reg, &buf, 1) != 0){
        printf("I2C Write Error at reg 0x%02X\n", reg);
        return -1;
    }

    return 0;
}

// --------------------- Data Functions ---------------------

int16_t QMC5883P_CombineBytes(uint8_t LSB, uint8_t MSB)
{	//for combining 2 different 8 bit register values into 1 16 bit value
    return (int16_t)(((uint16_t)MSB << 8) | LSB);

}

int QMC5883P_DataReady(void)
{
    uint8_t status;

    status = QMC5883P_readByte(STATUS_REG);

    if(status & 0x01)
        return 1;
    else
        return 0;
}

int QMC5883P_ReadMag(int16_t mag[3])
{
    uint8_t buffer[6];

    // Wait for data ready
    while(!QMC5883P_DataReady());

    if(I2C_ReadByte(QMC5883P_I2C_ADDR, DATA_X_LSB, buffer, 6) != 0)
        return -1;

    mag[0] = QMC5883P_CombineBytes(buffer[0], buffer[1]); // X
    mag[1] = QMC5883P_CombineBytes(buffer[2], buffer[3]); // Y
    mag[2] = QMC5883P_CombineBytes(buffer[4], buffer[5]); // Z

    return 0;
}

float QMC5883P_GetHeading(int16_t mag[3])
{
    float heading;

    heading = atan2((float)mag[1], (float)mag[0]);

    heading = heading * 180.0f / M_PI;

    if(heading < 0)
        heading += 360.0f;

    return heading;
}
