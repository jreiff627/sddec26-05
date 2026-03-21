#include "BNO055.h"


int BNO055_Quat_Init(void)
{
	if (BNO055_checkChipID() != 0) return -1;

	//reset chip
	BNO055_writeByte(SYS_TRIGGER, 0x20);

	HAL_Delay(700);

	//check again that sensor is back on
	if (BNO055_checkChipID() != 0) return -1;

	//set operation mode to CONFIG_MODE (pg. 53)
	BNO055_writeByte(OPR_MODE, BNO055_OPR_MODE_CONFIG);
	HAL_Delay(25);

	//self test all the sensors (BIST)
	BNO055_writeByte(SYS_TRIGGER, 0x01);

	HAL_Delay(400); //long delay for self test see page 50

	//see if BIST was successful (0) or failed (3)
	if(BNO055_readByte(SYS_ERR) != 0) return -1;

	//select page 0 for registers
	BNO055_writeByte(PAGE_ID, 0x00);
	HAL_Delay(25);

	//normal power mode pg 20
	BNO055_writeByte(PWR_MODE, 0x00);
	HAL_Delay(25);

	//change operation mode to fusion mode (NDOF)
	BNO055_writeByte(OPR_MODE, BNO055_OPR_MODE_NDOF_FMC);
	HAL_Delay(25);

	return 0;
}

int BNO055_checkChipID(void)
{	//This function is for verifying the BNO is connected and transmitting data
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = BNO055_readByte(BNO055_CHIP_ID) & 0xFF;

	if(chipIDRecieved != 0xA0)
	{
		//doesn't match 0xA0, number got from pg 60 user Manual
	    //printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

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

uint8_t BNO055_readByte(uint8_t reg)
{    // Read 1 byte from a register
    uint8_t buf;
    if(I2C_ReadByte(BNO055_I2C_ADDR, reg, &buf, 1) != 0){
        //printf("I2C Read Error at reg 0x%02X\n", reg);
        return 0;
    }

    return buf;
}

int BNO055_ReadBytes(uint8_t reg, uint8_t *pData, uint16_t len)
{
    HAL_StatusTypeDef status = HAL_I2C_Mem_Read(&hi2c1, (uint16_t)(BNO055_I2C_ADDR << 1), reg,
        I2C_MEMADD_SIZE_8BIT, pData, len, HAL_MAX_DELAY );
    return (status == HAL_OK) ? 0 : -1;
}


uint16_t BNO055_CombineBytes(uint8_t LSB, uint8_t MSB)
{	//for combining 2 different 8 bit register values into 1 16 bit value
    return (int16_t)(((uint16_t)MSB << 8) | LSB);

}


void BNO055_writeByte(uint8_t reg, uint8_t value)
{ //For writing 1 Byte to a register
    uint8_t buf = value;

    if(I2C_WriteByte(BNO055_I2C_ADDR, reg, &buf, 1) != 0){
       // printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

int BNO055_ReadQuaternion(BNO055_Quaternion_t *quat)
{

    uint8_t buf[8];
    int16_t raw_w, raw_x, raw_y, raw_z;

	//read all 8 bytes in one go
    if (I2C_ReadByte(BNO055_I2C_ADDR, QUA_DATA_W_LSB, buf, 8) != 0)
    {
       // printf("BNO055: quaternion read failed\r\n");
        return -1;
    }

    raw_w = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);
    raw_x = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);
    raw_y = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);
    raw_z = (int16_t)((uint16_t)buf[7] << 8 | buf[6]);

    const float scale = 1.0f / 16384.0f;

    quat->w = (float)raw_w * scale;
    quat->x = (float)raw_x * scale;
    quat->y = (float)raw_y * scale;
    quat->z = (float)raw_z * scale;

    return 0;
}

int BNO055_ReadEuler(BNO055_Euler_t *euler)
{
    uint8_t buf[6];
    int16_t raw_heading, raw_roll, raw_pitch;

    // Read all 6 Bytes in 1 go
    if (I2C_ReadByte(BNO055_I2C_ADDR, EUL_HEADING_LSB, buf, 6) != 0)
    {
        return -1;
    }

    raw_heading = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);
    raw_roll    = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);
    raw_pitch   = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);

    const float scale = 1.0f / 16.0f;

    euler->heading = raw_heading * scale;
    euler->roll    = raw_roll    * scale;
    euler->pitch   = raw_pitch   * scale;

    return 0;
}

//void BNO055_GyroAccelRead()
//{
//	int16_t imuData[7] = {0};
//	uint8_t buf[12];
//	int16_t raw[6];
//	float ICM_ax, ICM_ay, ICM_az, ICM_gx, ICM_gy, ICM_gz, ICM_temp;
//	float BNO_ax, BNO_ay, BNO_az, BNO_gx, BNO_gy, BNO_gz;
//
//	uint8_t status = ICM40609_readByte(0x2D);  // INT_STATUS
//	if (status & 0x08)  // DATA_RDY_INT bit
//	{
//	    IMU_ReadDataDirect(imuData);
//	}
//
//    ICM_ax = (float)imuData[0] / ACCEL_SCALE;
//    ICM_ay = (float)imuData[1] / ACCEL_SCALE;
//    ICM_az = (float)imuData[2] / ACCEL_SCALE;
//
//    ICM_ax *= 9.81;
//    ICM_ay *= 9.81;
//    ICM_az *= 9.81;
//
//    ICM_gx = (float)imuData[3] / GYRO_SCALE;
//    ICM_gy = (float)imuData[4] / GYRO_SCALE;
//    ICM_gz = (float)imuData[5] / GYRO_SCALE;
//
//    ICM_temp = ((float)imuData[6] / TEMP_SCALE) + TEMP_OFFSET;
//
//
//
//	BNO055_ReadBytes(0x08, buf, 6);
//	raw[0] = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);  // ax
//	raw[1] = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);  // ay
//	raw[2] = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);  // az
//
//	// Gyro: registers 0x14-0x19
//	BNO055_ReadBytes(0x14, buf, 6);
//	raw[3] = (int16_t)((uint16_t)buf[1] << 8 | buf[0]);  // gx
//	raw[4] = (int16_t)((uint16_t)buf[3] << 8 | buf[2]);  // gy
//	raw[5] = (int16_t)((uint16_t)buf[5] << 8 | buf[4]);  // gz
//
//	// Accel scale in NDOF is 100 LSB/m/s²
//	// Gyro scale in NDOF is 16 LSB/dps
//	BNO_ax = raw[0] / 100.0f;
//	BNO_ay = raw[1] / 100.0f;
//	BNO_az = raw[2] / 100.0f;
//
//	BNO_gx = raw[3] / 16.0f;
//	BNO_gy = raw[4] / 16.0f;
//	BNO_gz = raw[5] / 16.0f;
//}

