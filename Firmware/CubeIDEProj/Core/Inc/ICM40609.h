#ifndef ICM40609_H
#define ICM40609_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "stm32h7xx_hal.h"
#include "main.h"
extern SPI_HandleTypeDef hspi4;


//Config Chip Select GPIO output pin
#define SPI4_CS_LOW()   HAL_GPIO_WritePin(GPIOE, SPI4_CS_Pin_Pin, GPIO_PIN_RESET)
#define SPI4_CS_HIGH()  HAL_GPIO_WritePin(GPIOE, SPI4_CS_Pin_Pin, GPIO_PIN_SET)

//FIXME FOR TESTING ON NUCLEO BOARD
//#define SPI4_CS_LOW()   HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_RESET)
//#define SPI4_CS_HIGH()  HAL_GPIO_WritePin(GPIOD, GPIO_PIN_14, GPIO_PIN_SET)

#define ACCEL_SCALE  1024.0f
#define GYRO_SCALE   16.4f
#define TEMP_SCALE   132.48f
#define TEMP_OFFSET  25.0f

#define SPI_MAX_BUFFER 128 //16 Bytes -- FIXME maybe?
extern int16_t imu_data[7];  // [ax ay az gx gy gz temp]
#define FIFO_PACKET_SIZE 15

//Config Regs (BANK 0)
#define PWR_MGMT0 0x4E
#define GYR_CONFIG0 0x4F
#define GYR_CONFIG1 0x51
#define ACC_CONFIG0 0x50
#define ACC_CONFIG1 0x53
#define GYR_ACC_CONFIG0 0x52
#define DEVICE_CONFIG 0x11
#define SELF_TEST_CONFIG 0x70
#define INTF_CONFIG0 0x4C
#define INTF_CONFIG1 0x4D
#define FIFO_CONFIG 0x16
#define FIFO_CONFIG1 0x5F
#define ICM40609_CHIP_ID 0x75  //should be 0x3B
#define REG_BANK_SEL 0x76


//Accel Data (BANK 0)
#define ACC_DATA_X_LSB 0x20
#define ACC_DATA_X_MSB 0x1F
#define ACC_DATA_Y_LSB 0x22
#define ACC_DATA_Y_MSB 0x21
#define ACC_DATA_Z_LSB 0x24
#define ACC_DATA_Z_MSB 0x23

//Gyro Data (BANK 0)
#define GYR_DATA_X_LSB 0x26
#define GYR_DATA_X_MSB 0x25
#define GYR_DATA_Y_LSB 0x28
#define GYR_DATA_Y_MSB 0x27
#define GYR_DATA_Z_LSB 0x2A
#define GYR_DATA_Z_MSB 0x29

//Temperature Regs (BANK 0)
#define TEMP_DATA1 0x1D
#define TEMP_DATA0 0x1E

//data reading Regs
#define FIFO_COUNTH 0x2E
#define FIFO_COUNTL 0x2F
#define FIFO_DATA 0x30
#define INT_STATUS 0x2D

typedef struct {
    float biasX;
    float biasY;
    float biasZ;
} GyroBias;

// default gyroscope update frequency for the IMU
// [ bits 7-5  ][ 4 ][ bits 3-0 ]
// [ gyro freq ][ R ][ gyro ODR ]
typedef enum
{
    UPDATE2000 	= 0x01,
	UPDATE1000	= 0x11,
	UPDATE500	= 0x21,
	UPDATE250	= 0x31,
	UPDATE125	= 0x41,
	UPDATE62	= 0x51,
	UPDATE31	= 0x61,
	UPDATE15	= 0x71,
} gyro_freq_type;

//Init Functions
int ICM40609_checkConnectivity(void);
int ICM40609_checkChipID(void);
int ICM40609_Init(void);
int ICM40609_softReset(void);
int ICM40609_deviceConfig(void);
int ICM40609_accelConfig(void);
int ICM40609_gyroConfig(void);
int ICM40609_fifoConfig(void);
void SPI_LoopbackTest(void);

//SPI Functions -- Note that ICM40609 only has 1 Byte Registers
uint8_t ICM40609_readByte(uint8_t reg);
int ICM40609_writeByte(uint8_t reg, uint8_t* value);
int SPI_ReadBytes(uint8_t regAddr, uint8_t *pData, uint16_t size);
int SPI_WriteBytes(uint8_t regAddr, uint8_t *pData, uint16_t size);
void calibrateGyroBias(GyroBias *bias);

//Data Functions
uint16_t ICM40609_getFIFOCount(void);
int ICM40609_readFIFO(uint8_t *buffer, uint16_t length);
void IMU_ReadData(int16_t *imuData);
void ICM40609_parsePacket(uint8_t *buf, int16_t *data);
void IMU_ReadDataDirect(int16_t *imuData);
void IMU_ScaleData(int16_t *rawData, float *scaledData);

//Getter Functions
uint8_t IMU_getGyroUpdateFrequency( void );

//Setter Functions
void IMU_setGyroUpdateFrequency( uint8_t new_gyro_freq );

#endif // ICM40609_H

