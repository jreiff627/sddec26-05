#ifndef MMC5983MA_H_
#define MMC5983MA_H_

//includes//////////////
#include "main.h"
#include <stdint.h>
#include <math.h>
//extern I2C_HandleTypeDef hi2c4;
extern I2C_HandleTypeDef hi2c1;

#define MMC5983MA_I2C_ADDR  0x30

//Register Macros
#define MMC5983MA_CHIPID     0x2F
#define XOUT_MSB			 0x00
#define XOUT_LSB			 0x01
#define YOUT_MSB			 0x02
#define YOUT_LSB			 0x03
#define ZOUT_MSB			 0x04
#define ZOUT_LSB			 0x05
#define XYZOUT_2			 0x06
#define TEMP_OUT			 0x07
#define MMC5983MA_STATUS	 0x08
#define MMC5983MA_CTRL0 	 0x09
#define MMC5983MA_CTRL1 	 0x0A
#define MMC5983MA_CTRL2 	 0x0B


//Init Functions
int MMC5983MA_init(void);
int MMC5983MA_checkChipID(void);
int MMC5983MA_SoftReset(void);
int MMC5983MA_Config(void);
int MMC5983MA_startMeas(void);
int MMC5983MA_ReadXYZ(int32_t *x, int32_t *y, int32_t *z);
int MMC5983MA_ReadXYZ_uT(float *x, float *y, float *z);
float MMC5983MA_RawTo_uT(int32_t raw);
float MMC5983MA_RawToGauss(int32_t raw);
int MMC5983MA_getHeading(float *heading);

//I2C Functions
void MMC5983MA_write8(uint8_t reg, uint8_t value);
uint8_t MMC5983MA_read8(uint8_t reg);
int MMC5983MA_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int MMC5983MA_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);

#endif /* MMC5983MA_H_ */
