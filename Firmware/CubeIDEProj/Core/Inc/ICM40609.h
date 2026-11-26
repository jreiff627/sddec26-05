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

//testing Regs
#define R_FIFO_CONFIG          0x16
#define R_INT_STATUS           0x2D
#define R_SIGNAL_PATH_RESET    0x4B
#define R_TMST_CONFIG          0x54
#define R_FIFO_LOST_PKT0       0x6C

/* ---- Bits ---- */
#define FIFO_MODE_BYPASS       0x00
#define FIFO_MODE_STREAM       0x40
#define INT_STATUS_FIFO_FULL   (1u << 1)
#define SPR_FIFO_FLUSH         (1u << 1)
#define INTF0_FIFO_COUNT_REC   (1u << 6)
#define INTF0_COUNT_BIG_END    (1u << 5)
#define INTF0_DATA_BIG_END     (1u << 4)
#define PWR_SENSORS_MASK       0x0F
#define PWR_SENSORS_LN         0x0F
#define TMST_EN                (1u << 0)
#define TMST_FSYNC_EN          (1u << 1)
#define TMST_DELTA_EN          (1u << 2)
#define TMST_RES_16US          (1u << 3)
#define FIFO1_RESUME_PARTIAL   (1u << 6)
#define FIFO1_TEMP_GYRO_ACCEL  0x07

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

typedef struct {
    uint32_t odr_hz;
    uint32_t duration_ms;
    uint32_t packets_ok;        // good FIFO packets received
    uint32_t samples_lost;      // missing samples, from gaps in the sensor's own timestamps
    uint32_t hw_lost_pkts;      // chip's own FIFO_LOST_PKT counter, delta over the run
    uint32_t gap_events;        // number of separate gaps (one gap can lose many samples)
    uint32_t overflow_events;   // FIFO_FULL flag seen: we didn't drain fast enough
    uint32_t bad_headers;       // corrupt / misaligned packet -> FIFO flushed to resync
    uint32_t invalid_samples;   // packets carrying the -32768 "no valid data" marker
    uint32_t reads_failed;      // SPI/HAL errors
    uint32_t ts_anomalies;      // timestamp step < 0.5T (duplicate / out of order)
    uint32_t peak_fifo_bytes;   // highest FIFO fill seen (headroom indicator)
    uint32_t service_calls;
    uint32_t max_service_us;    // longest single drain (SPI cost)
} imu_loss_stats_t;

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

//testing Functions
int  IMU_LossTest_Begin(uint32_t odr_hz);
void IMU_LossTest_Service(void);
int  IMU_LossTest_End(imu_loss_stats_t *out);
int IMU_LossTest_Run(uint32_t odr_hz, uint32_t duration_ms,uint32_t service_period_us, imu_loss_stats_t *out);

#endif // ICM40609_H

