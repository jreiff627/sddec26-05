#ifndef MMC5983MA_H_
#define MMC5983MA_H_

//includes//////////////
#include "main.h"
#include <stdint.h>
#include <math.h>
extern I2C_HandleTypeDef hi2c4;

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

#define MMC_ST_MEAS_M_DONE     0x01
#define MMC_ST_MEAS_T_DONE     0x02

#define MMC_CTRL0_TM_M         0x01
#define MMC_CTRL0_TM_T         0x02
#define MMC_CTRL0_SET          0x08
#define MMC_CTRL0_RESET        0x10

#define MMC_CTRL1_BW_4MS       0x01

#define MMC_MEAS_TIMEOUT_MS    20u
#define MMC_NULL_COUNTS        131072
#define MMC_COUNTS_PER_G       16384
#define MMC_FULL_SCALE         262143u

#define MMC_FROZEN_RUN  5u
typedef struct {
    uint32_t duration_ms;
    uint32_t triggered;            // measurements started
    uint32_t received;             // measurements completed and read OK
    uint32_t timeouts;             // started but Meas_M_Done never came: lost
    uint32_t bus_errors;           // HAL I2C error / NACK / timeout / busy
    uint32_t saturated;            // an axis read 0 or full scale
    uint32_t repeats;              // sample identical to the previous one
    uint32_t max_identical_run;    // longest run of identical samples
    uint32_t partid_fail;          // periodic part-ID check failed
    uint32_t rate_hz;              // measured sample rate
    uint32_t max_meas_us;          // slowest trigger -> data read
    int      setreset_ran;         // 1 if the SET/RESET check completed
    uint32_t field_mG;             // |H| from SET/RESET (offset removed), mG
    int32_t  last_mG[3];           // last X/Y/Z reading, offset removed, mG
    int      temp_ran;             // 1 if the temperature read completed
    int32_t  temp_deci_c;          // temperature, 0.1 C
} mmc_loss_stats_t;

typedef struct {
    float    x_uT;
    float    y_uT;
    float    z_uT;
    float    heading;   // degrees, 0..360
    uint32_t tick;      // HAL_GetTick() at last good read
    uint8_t  valid;     // 0 until the first successful read
} MagData_t;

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
float MMC5983MA_getHeading(void);

//I2C Functions
void MMC5983MA_write8(uint8_t reg, uint8_t value);
uint8_t MMC5983MA_read8(uint8_t reg);
int MMC5983MA_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int MMC5983MA_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);

//testing
int MMC5983MA_LossTest_Run(uint32_t duration_ms, mmc_loss_stats_t *out);

#endif /* MMC5983MA_H_ */
