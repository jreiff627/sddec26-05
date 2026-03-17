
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

    HAL_Delay(10);

    //soft reset
    if (DPS368_softReset() != 0) return -1;

    HAL_Delay(10);

    //check ChipID again
    if (DPS368_checkChipID() != 0) return -1;

    HAL_Delay(10);

	//read the coefficients
    if (calibrationCoefficients() != 0) return -1;

    HAL_Delay(10);

    //config pressure sensor
    if (DPS368_PRSConfig() != 0) return -1;

    HAL_Delay(10);

    //config temp sensor
    if (DPS368_TempConfig() != 0) return -1;

    HAL_Delay(10);

    //set operating mode
    if (DPS368_startMeasurement() != 0) return -1;

    HAL_Delay(10);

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

	if(chipIDRecieved != 0x10)
	{	//doesn't match 0x10, number got from pg 37 user Manual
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
	 HAL_Delay(10);
	return 0;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_PRSConfig
///
/// Description: Configures the pressure sensor measurement rate
/// and oversampling settings by modifying the PRS_CONFIG register.
/// Current configuration sets 128 Hz measurement rate with 8x
/// oversampling.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_PRSConfig(void)
{
	uint8_t prsConfigVal = 0;

	prsConfigVal = DPS368_read8(PRS_CONFIG);

    // 128Hz with 8 OSR
	prsConfigVal &= 0x80;
	prsConfigVal |= 0x73;

	DPS368_write8(PRS_CONFIG, prsConfigVal);

	return 0;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_TempConfig
///
/// Description: Configures the temperature sensor measurement rate
/// and oversampling settings by modifying the TMP_CONFIG register.
/// Current configuration sets 128 Hz measurement rate with 8x
/// oversampling.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_TempConfig(void)
{
    uint8_t tempConfigVal = 0;

    tempConfigVal = DPS368_read8(TEMP_CONFIG);

    // 128Hz with 8 OSR
    tempConfigVal &= 0x80;
    tempConfigVal |= 0x73;

    DPS368_write8(TEMP_CONFIG, tempConfigVal);

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: DPS368_startMeasurement
///
/// Description: Enables continuous background measurement mode
/// for both pressure and temperature by configuring the MEAS_CONFIG
/// register. This allows the sensor to continuously update data
/// without requiring manual triggering.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_startMeasurement(void)
{
    uint8_t measConfigVal = 0;

    measConfigVal = DPS368_read8(MEAS_CONFIG);

    // Continuous pressure and temp measurement
    measConfigVal &= 0xF8;
    measConfigVal |= 0x03;

    DPS368_write8(MEAS_CONFIG, measConfigVal);

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: calibrationCoefficients
///
/// Description: Reads calibration coefficients from the DPS368
/// internal registers and converts them into signed integer values
/// used for pressure and temperature compensation. The function
/// waits until the coefficient ready flag is set before reading.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int calibrationCoefficients(void)
{
	//wait until coefficients are ready
    uint8_t coefRdy = 0;

	while(!(coefRdy & 0x80))
	{
		coefRdy = DPS368_read8(MEAS_CONFIG);

	}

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

// --------------------- Data Reading Functions ---------------------
///////////////////////////////////////////////////////////////
/// Function: DPS368_compute
///
/// Description: Reads raw pressure and temperature measurements
/// from the DPS368 sensor, applies scaling based on the configured
/// oversampling rate, and computes compensated temperature (°C)
/// and pressure (Pa) using calibration coefficients from the
/// device datasheet.
///
/// Inputs:
/// temperature - Pointer to float where computed temperature (°C)
///               will be stored
/// pressure    - Pointer to float where computed pressure (Pa)
///               will be stored
///
/// Outputs:
/// 0 on success; -1 on failure
///
///////////////////////////////////////////////////////////////
int DPS368_compute(float *temperature, float *pressure)
{
	uint8_t rawTempVals[3], rawPressVals[3];
	int32_t rawTemp, rawPress;

    uint8_t dataRdy = 0;

	//wait until temp data is ready
	while(!(dataRdy & 0x20))
	{
		dataRdy = DPS368_read8(MEAS_CONFIG);

	}

    if (DPS368_ReadBytes(DPS368_I2C_ADDR, TEMP_MEAS_B2, rawTempVals, 3) != 0) return -1;

	//wait until pressure data is ready
	while(!(dataRdy & 0x10))
	{
		dataRdy = DPS368_read8(MEAS_CONFIG);

	}

    if (DPS368_ReadBytes(DPS368_I2C_ADDR, PRS_MEAS_B2, rawPressVals, 3) != 0) return -1;

    rawTemp = (rawTempVals[0] << 16) | (rawTempVals[1] << 8) | rawTempVals[2];
    if (rawTemp & (1 << 23)) rawTemp -= (1 << 24);
    rawPress = (rawPressVals[0] << 16) | (rawPressVals[1] << 8) | rawPressVals[2];
    if (rawPress & (1 << 23)) rawPress -= (1 << 24);

    // Scale raw values
    float Traw_sc = (float) rawTemp / DPS368_SCALE_FACTOR;
    float Praw_sc = (float) rawPress / DPS368_SCALE_FACTOR;

    // Temperature (C)
    *temperature = (c0 * 0.5f) + (c1 * Traw_sc);

    // Pressure (Pa)
    *pressure = c00 + Praw_sc * (c10 + Praw_sc * (c20 + Praw_sc * c30)) +
        Traw_sc * c01 + Traw_sc * Praw_sc * (c11 + Praw_sc * c21);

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
