/*
 * ENS220.h
 *
 *  Created on: Dec 4, 2025
 *      Author: Jessica
 */

#ifndef INC_ENS220_H_
#define INC_ENS220_H_

#include <stdint.h>
#include "stm32h7xx_hal.h"
#include "DPS368.h"
extern I2C_HandleTypeDef hi2c2;

#define ENS220_TEST_I2C        hi2c2
#define ENS_I2C_TIMEOUT_MS     10u
#define ENS_I2C_ADDR           (0x20u << 1)

#define ENS220_chipIDLReg             0x00
#define ENS220_chipIDHReg        	  0x01
#define ENS220_modeConfigReg          0x06
#define ENS220_measConfigReg		  0x07
#define ENS_R_STBY_CFG         		  0x08
#define ENS_R_OVS_CFG        		  0x09
#define ENS_R_FIFO_CFG     			  0x13
#define ENS220_deviceStatReg		  0x14
#define ENS220_pressureOutLReg	      0x18
#define ENS220_pressureOutHReg	      0x19
#define ENS220_pressureOutXLReg	      0x17
#define ENS220_tempOutLReg	    	  0x1A
#define ENS220_tempOutHReg	   		  0x1B
#define ENS220_I2C_ADDR				  0x20
#define ENS_R_PRESS_OUT_F 		      0x27

#define ENS_MODE_HP            0x80
#define ENS_MODE_FIFO          0x20
#define ENS_MODE_START         0x10
#define ENS_MODE_RESET         0x08
#define ENS_MODE_MEAS_T        0x02
#define ENS_MODE_MEAS_P        0x01

#define ENS_FIFO_CLEAR         0x20
#define ENS_DS_PO              0x08
#define ENS_DS_TO              0x04
#define ENS_DS_TR              0x01
#define ENS_FS_FF              0x04
#define ENS220_TEST_NOMINAL_HZ  970u


#define ENS_FIFO_DEPTH         32u
#define ENS_P_MIN_RAW          (30000u * 64u)
#define ENS_P_MAX_RAW          (120000u * 64u)
#define ENS_T_MIN_RAW          29843u
#define ENS_T_MAX_RAW          45843u

typedef struct {
    uint32_t duration_ms;
    uint32_t received;           // pressure samples read from the FIFO
    uint32_t overflow_events;    // DATA_STAT.PO seen: FIFO overwrote >= 1 sample
    uint32_t fifo_full_seen;     // FIFO hit 32 entries (one step from losing data)
    uint32_t bus_errors;         // HAL I2C error / NACK / timeout / busy
    uint32_t empty_reads;        // 0x000000 read from FIFO (should never happen)
    uint32_t out_of_range;       // pressure outside 300..1200 hPa
    uint32_t temp_reads;
    uint32_t temp_out_of_range;  // temperature outside -40..85 C
    uint32_t temp_overwrites;    // DATA_STAT.TO: a temperature was missed
    uint32_t partid_fail;        // periodic part-ID check failed
    uint32_t peak_fill;          // highest FIFO fill seen (0..32)
    uint32_t rate_hz;            // measured pressure sample rate
    uint32_t max_service_us;     // longest single drain
    uint32_t last_pressure_pa;   // last good reading, Pa
    int32_t  last_temp_centi_c;  // last good reading, 0.01 C
} ens220_loss_stats_t;


//typedef struct {
//    float temp;
//    float pressure;
//    uint32_t tick;
//} ENSBaroData_t;

int ENS220_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
int ENS220_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);
void ENS220_write8(uint8_t reg, uint8_t value);
uint8_t ENS220_read8(uint8_t reg);

int ENS220_init(void);
int ENS220_softReset(void);
int ENS220_measConfig(void);
float ENS220_readTemp_poll(void);
float ENS220_readPressure_poll(void);
int ENS220_startOneShot(void);
int ENS220_checkChipID(void);

void ENS220_readAll(void);

int ENS220_LossTest_Run(uint32_t duration_ms, uint32_t service_period_us, ens220_loss_stats_t *out);

#endif /* INC_ENS220_H_ */
