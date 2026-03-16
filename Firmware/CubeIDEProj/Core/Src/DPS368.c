
#include "DPS368.h"

//global variables for calibration coefficients - table 8.11 in datasheet
int32_t c00, c10;
int16_t c0, c1, c01, c11, c20, c21, c30;

// --------------------- Init Functions ---------------------

///////////////////////////////////////////////////////////////
/// Function: DPS368_init
///
/// Description:Initializes the DPS368 Barometer by checking chip ID, performing
/// a soft reset and configuring device. Sequence Based on page 17 of user manual
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_init(void)
{
	//check ChipID
    if (DPS368_checkChipID() != 0) return -1;

    //soft reset
    if (DPS368_softReset() != 0) return -1;

    //check ChipID again
    if (DPS368_checkChipID() != 0) return -1;

	//read the coefficients
    if (calibrationCoefficients() != 0) return -1;

    //config pressure sensor
    if (DPS368_PRSConfig() != 0) return -1;

    //config temp sensor
    if (DPS368_TempConfig() != 0) return -1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_checkChipID
///
/// Description:Verifies that the DPS368 Barometer is connected and
/// responding by reading the CHIP_ID register.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 if chip ID matches expected value; -1 otherwise
///
///////////////////////////////////////////////////////////////
int DPS368_checkChipID(void)
{
	uint8_t chipIDRecieved = 0;

	chipIDRecieved = DPS368_read8(DPS368_CHIPID);

	if(chipIDRecieved != 0x10){
		//doesn't match 0x10, number got from pg 37 user Manual
	    printf("Unexpected Chip ID: 0x%04X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_softReset
///
/// Description:Performs a soft reset of the Barometer by
/// writing to the RESET_REG register.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_softReset(void)
{
	DPS368_write8(RESET_REG, 0x09);
	return 0;
}

int DPS368_PRSConfig(void)
{
	uint8_t prsConfigVal = 0;

	prsConfigVal = DPS368_read8(PRS_CONFIG);

	//128 measurements per second with 128 over-sampling rate
	prsConfigVal &= 0x80;
	prsConfigVal |= 0x77;

	DPS368_write8(PRS_CONFIG, prsConfigVal);

	return 0;
}

int DPS368_TempConfig(void)
{
	return 0;
}

int calibrationCoefficients(void)
{
	uint8_t calVals[18];

    if (DPS368_ReadBytes(DPS368_I2C_ADDR, COEF0, calVals, 18) != 0)
    	return -1;

    c0 = (calVals[0] << 4) | ((calVals[1] >> 4)& 0x0F);
    c1 = ((calVals[1] & 0x0F) << 8) | calVals[2];
    c00 = (calVals[3] << 12) | (calVals[4] << 4) | ((calVals[5] >> 4) & 0x0F);
    c10 = ((calVals[5] & 0x0F) << 16) | (calVals[6] << 8) | calVals[7];
    c01 = (calVals[8] << 8)  | calVals[9];
    c11 = (calVals[10] << 8) | calVals[11];
    c20 = (calVals[12] << 8) | calVals[13];
    c21 = (calVals[14] << 8) | calVals[15];
    c30 = (calVals[16] << 8) | calVals[17];

    //Sign Extension
    if (c0 & (1 << 11))  c0 -= (1 << 12);
    if (c1 & (1 << 11))  c1 -= (1 << 12);

    if (c00 & (1 << 19)) c00 -= (1 << 20);
    if (c10 & (1 << 19)) c10 -= (1 << 20);

    if (c01 & (1 << 15)) c01 -= (1 << 16);
    if (c11 & (1 << 15)) c11 -= (1 << 16);
    if (c20 & (1 << 15)) c20 -= (1 << 16);
    if (c21 & (1 << 15)) c21 -= (1 << 16);
    if (c30 & (1 << 15)) c30 -= (1 << 16);

	return 0;
}

// --------------------- I2C Functions ---------------------

///////////////////////////////////////////////////////////////
/// Function: DPS368_ReadBytes
///
/// Description: Reads multiple bytes from I2C device starting at regAddr
///
/// Inputs:
/// devAddr - address of device
/// regAddr - Starting register address
/// pData   - Pointer to buffer to store read data
/// size    - Number of bytes to read
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;

    return -1;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_WriteBytes
///
/// Description: Writes multiple bytes to I2C device starting at regAddr
///
/// Inputs:
/// devAddr - address of device
/// regAddr - Starting register address
/// pData   - Pointer to data to write
/// size    - Number of bytes to write
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;

    return -1;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_write8
///
/// Description: Writes a single byte to a register via I2C
///
/// Inputs:
/// reg   - Register address
/// value - Pointer to byte value to write
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
void DPS368_write8(uint8_t reg, uint8_t value)
{
    if (DPS368_WriteBytes(DPS368_I2C_ADDR, reg, &value, 1) != 0)
    {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_read8
///
/// Description: Reads a single byte from a register via I2C
///
/// Inputs:
/// reg - Register address
///
/// Outputs:
/// Value read from the register
///
///////////////////////////////////////////////////////////////
uint8_t DPS368_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (DPS368_ReadBytes(DPS368_I2C_ADDR, reg, &val, 1) != 0)
    {
        printf("I2C Read Error at reg 0x%02X\n", reg);
    }
    return val;
}
