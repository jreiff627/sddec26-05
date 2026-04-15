#ifndef BNO055_H
#define BNO055_H

#include <stdint.h>
#include "stm32h7xx_hal.h"
#include "main.h"
extern I2C_HandleTypeDef hi2c1;

// Register addresses on Page 0 of register space
//IDs
#define BNO055_CHIP_ID  0x00// expected 0xA0
#define ACC_ID 0x01 // expected 0xFB
#define MAG_ID 0x02 // expected 0x32
#define GYR_ID 0x03 //expected 0x0F
#define PAGE_ID 0x07 //want to be on page 0

//Accelerometer Registers
//#define ACC_DATA_X_LSB 0x08
//#define ACC_DATA_X_MSB 0x09
//#define ACC_DATA_Y_LSB 0x0A
//#define ACC_DATA_Y_MSB 0x0B
//#define ACC_DATA_Z_LSB 0x0C
//#define ACC_DATA_Z_MSB 0x0D

//Magnetometer Registers
#define MAG_DATA_X_LSB 0x0E
#define MAG_DATA_X_MSB 0x0F
#define MAG_DATA_Y_LSB 0x10
#define MAG_DATA_Y_MSB 0x11
#define MAG_DATA_Z_LSB 0x12
#define MAG_DATA_Z_MSB 0x13

//Gyro Registers
//#define BNO_GYR_DATA_X_LSB 0x14
//#define BNO_GYR_DATA_X_MSB 0x15
//#define BNO_GYR_DATA_Y_LSB 0x16
//#define BNO_GYR_DATA_Y_MSB 0x17
//#define BNO_GYR_DATA_Z_LSB 0x18
//#define BNO_GYR_DATA_Z_MSB 0x19

//Quaternion Output Registers
#define QUA_DATA_W_LSB 0x20
#define QUA_DATA_W_MSB 0x21
#define QUA_DATA_X_LSB 0x22
#define QUA_DATA_X_MSB 0x23
#define QUA_DATA_Y_LSB 0x24
#define QUA_DATA_Y_MSB 0x25
#define QUA_DATA_Z_LSB 0x26
#define QUA_DATA_Z_MSB 0x27

#define TEMP 0x34

//Euler Registers
#define EUL_HEADING_LSB 0x1A
#define EUL_HEADING_MSB 0x1B
#define EUL_ROLL_LSB 0x1C
#define EUL_ROLL_MSB 0x1D
#define EUL_PITCH_LSB 0x1E
#define EUL_PITCH_MSB 0x1F

//Settings Registers
#define CALIB_STAT 0x35
#define ST_RESULT 0x36
#define SYS_ERR 0x3A
#define OPR_MODE 0x3D
#define PWR_MODE 0x3E
#define SYS_TRIGGER 0x3F

#define BNO055_I2C_ADDR 0x29 //COM3 gnd 0x28 -- COM3 high 0x29

//operating modes
typedef enum {
    BNO055_OPR_MODE_CONFIG   = 0x00,
    BNO055_OPR_MODE_ACCONLY  = 0x01,
    BNO055_OPR_MODE_MAGONLY  = 0x02,
    BNO055_OPR_MODE_GYROONLY = 0x03,
    BNO055_OPR_MODE_ACCMAG   = 0x04,
    BNO055_OPR_MODE_ACCGYRO  = 0x05,
    BNO055_OPR_MODE_MAGGYRO  = 0x06,
    BNO055_OPR_MODE_AMG      = 0x07,
    BNO055_OPR_MODE_IMU      = 0x08,
    BNO055_OPR_MODE_COMPASS  = 0x09,
    BNO055_OPR_MODE_M4G      = 0x0A,
    BNO055_OPR_MODE_NDOF	 = 0x0B,  // NDOF without fast-mag-cal
    BNO055_OPR_MODE_NDOF_FMC = 0x0C   // NDOF with fast-mag-cal
} BNO055_OprMode_t;

//quaternion struct
typedef struct {
    int16_t w;
    int16_t x;
    int16_t y;
    int16_t z;
} BNO055_Quaternion_t;

//calibration struct
typedef struct {
    uint8_t sys;
    uint8_t gyro;
    uint8_t accel;
    uint8_t mag;
} BNO055_CalibStatus_t;


typedef struct {
    float heading;   // Z axis
    float roll;      // X axis
    float pitch;     // Y axis
} BNO055_Euler_t;

//functions
int BNO055_checkChipID(void);
int BNO055_Quat_Init(void);
int BNO055_ReadQuaternion(int16_t *quat);
int BNO055_ReadEuler(BNO055_Euler_t *euler);
void BNO055_ScaleQuat(int16_t *rawData, float *scaledData);
int BNO055_GetQuatValues(float *quat);


//I2C Functions -- Note that BNO055 only has 1 Byte Registers
uint8_t BNO055_readByte(uint8_t reg);
int BNO055_ReadBytes(uint8_t reg, uint8_t *pData, uint16_t len);
void BNO055_writeByte(uint8_t reg, uint8_t value);
int I2C_ReadByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int I2C_WriteByte(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
uint16_t BNO055_CombineBytes(uint8_t LSB, uint8_t MSB);


#endif // BNO055_H
