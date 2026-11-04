/*
 * ENS220.c
 *
 *  Created on: Dec 4, 2025
 *      Author: Jessica
 */

#include <stdio.h>
#include <stdint.h>
#include "ENS220.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

int ENS220_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
	switch ( HAL_I2C_Mem_Read( &hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT, pData, size, HAL_30S_DELAY ) )
	{
		case HAL_OK:
			return 1;
			break;
		case HAL_BUSY:
			return -1;
		default:
    		return 0;
			break;
	}
}

int ENS220_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size) {
    if (HAL_I2C_Mem_Write(&hi2c2, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                          pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    return -1;
}

void ENS220_write8(uint8_t reg, uint8_t value)
{
    if (ENS220_WriteBytes(ENS220_I2C_ADDR, reg, &value, 1) != 0) {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

uint8_t ENS220_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (ENS220_ReadBytes(ENS220_I2C_ADDR, reg, &val, 1) == 0) 
	{
        printf("I2C Read Error at reg 0x%02X\n", reg);
    }
	else if(ENS220_ReadBytes(ENS220_I2C_ADDR, reg, &val, 1) == -1)
	{
		printf("Peripheral currently locked");
	}
    return val;
}

int ENS220_init(void){
    if (ENS220_checkChipID() != 1) return -1;

	if (ENS220_softReset() != 0) return -1;

	if (ENS220_measConfig() != 0) return -1;

    ENS220_write8(ENS220_modeConfigReg, 0x13);

	return 0;
}


int ENS220_softReset(void){
	//Function for reseting the ENS220 -- pg. 28 of User Manual see Table 12
	ENS220_write8(ENS220_modeConfigReg, 0x08);
	HAL_Delay(20);

	//turn high power mode on
	ENS220_write8(ENS220_modeConfigReg, 0x80);
	HAL_Delay(20);

	return 0;
}


int ENS220_measConfig(void){
	uint8_t config = 0;

	config = ENS220_read8(ENS220_measConfigReg);

	config &= 0xE0; //preserve bits 5:7
	config |= 0x1B; //setting based on Table 35

	ENS220_write8(ENS220_measConfigReg, config);

	return 0;
}

float ENS220_readTemp_poll(void){
	uint8_t status = 0;
	int timeOut = 1000;

	status = ENS220_read8(ENS220_deviceStatReg);

	while ( !(status & 0x01) ){
		timeOut--;

		//poll until flag
		status = ENS220_read8(ENS220_deviceStatReg);

		if(timeOut <= 1){
			printf("ENS220 Read Temp Timed out");
			return -1;
		}
	}

	uint8_t tempL = ENS220_read8(ENS220_tempOutLReg);
	uint8_t tempH = ENS220_read8(ENS220_tempOutHReg);

	uint16_t rawTemp = (tempH << 8) | tempL; //bit magic

	//conversion provided in Table 33 of DataSheet
	//T = val/128 -273.15 -- ans in Celcius
	float tempC = (float)rawTemp/128.0 - 273.15;

	return tempC;
}


float ENS220_readPressure_poll(void){
	uint8_t status = 0;
	int timeOut = 1000;
	status = ENS220_read8(ENS220_deviceStatReg);

	while ( !(status & 0x02) ){
		timeOut --;
		//poll until flag
		status = ENS220_read8(ENS220_deviceStatReg);

		if(timeOut <= 1){
			printf("Read Pressure Timed out");
			return -1;
		}
	}

	uint8_t pressureL = ENS220_read8(ENS220_pressureOutLReg);
	uint8_t pressureH = ENS220_read8(ENS220_pressureOutHReg);
	uint8_t pressureXL = ENS220_read8(ENS220_pressureOutXLReg);

	uint32_t rawPressure = (pressureH << 16) | (pressureL << 8) | pressureXL; //bit magic

	//conversion provided in Table 32 of DataSheet
	//P = val/64-- ans in pascals
	float pressure = (float)rawPressure/64.0;

	return pressure;
}

//This function is for verifying the ENS220 is connected and transmitting data
int ENS220_checkChipID( void )
{
	uint8_t chipIDL = 0;
	uint8_t chipIDH = 0;
	uint16_t chipIDRecieved = 0;

	chipIDL = ENS220_read8(ENS220_chipIDLReg);
	chipIDH = ENS220_read8(ENS220_chipIDHReg);

	chipIDRecieved = (chipIDH <<8) | chipIDL;

	if( chipIDRecieved == 0x0321 )
	{
		return 1;
	}	
	else if ( chipIDRecieved != 0 )
	{
		//doesn't match 0x0321, number got from pg 27 user Manual
	    printf("Unexpected ENS220 Chip ID: 0x%04X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int ENS220_startOneShot(void){

	//FIXME -- IDK
	ENS220_write8(ENS220_modeConfigReg, 0x81);

    return 0;
}

void ENS220_readAll(void){
    float temp, pressure = 0;

    //read pressure
    pressure = ENS220_readPressure_poll();

    // Read temperature
    temp = ENS220_readTemp_poll();
}

// --------------- TESTING ---------------

static struct {
    uint8_t  sv_mode, sv_meas, sv_stby, sv_ovs, sv_fifo;
    uint32_t start_tick;
    uint8_t  buf[ENS_FIFO_DEPTH * 3];
    ens220_loss_stats_t st;
} ens;


static int ens_rd(uint8_t reg, uint8_t *p, uint16_t n)
{
    return (HAL_I2C_Mem_Read(&ENS220_TEST_I2C, ENS_I2C_ADDR, reg,
                             I2C_MEMADD_SIZE_8BIT, p, n, ENS_I2C_TIMEOUT_MS) == HAL_OK) ? 0 : -1;
}

static int ens_wr(uint8_t reg, uint8_t v)
{
    return (HAL_I2C_Mem_Write(&ENS220_TEST_I2C, ENS_I2C_ADDR, reg,
                              I2C_MEMADD_SIZE_8BIT, &v, 1, ENS_I2C_TIMEOUT_MS) == HAL_OK) ? 0 : -1;
}

static void ens_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static int ens_begin(void)
{
    memset(&ens, 0, sizeof(ens));

    // MODE_CFG is readable in any power mode; the rest need HP=1 (sec 6.4)
    if (ens_rd(ENS220_modeConfigReg, &ens.sv_mode, 1)) return -1;

    // Stop, high power so every register is reachable; 0.5 ms before next access
    if (ens_wr(ENS220_modeConfigReg, ENS_MODE_HP)) return -1;
    HAL_Delay(1);

    if (ens_rd(ENS220_measConfigReg, &ens.sv_meas, 1) ||
        ens_rd(ENS_R_STBY_CFG, &ens.sv_stby, 1) ||
        ens_rd(ENS_R_OVS_CFG,  &ens.sv_ovs,  1) ||
        ens_rd(ENS_R_FIFO_CFG, &ens.sv_fifo, 1))
        return -1;

    // Fastest rate: P_CONV = 1 ms, PT_RATE = 256:1, continuous, no oversampling (Table 35 "highest data rate" row, ~970 Hz) */
    if (ens_wr(ENS220_measConfigReg, 0x07)) return -1;
    if (ens_wr(ENS_R_STBY_CFG, 0x00)) return -1;
    if (ens_wr(ENS_R_OVS_CFG,  0x00)) return -1;
    if (ens_wr(ENS_R_FIFO_CFG, ENS_FIFO_CLEAR)) return -1;

    // HP + FIFO + START + P + T = 0xB3 (same as datasheet example 9.5.2)
    if (ens_wr(ENS220_modeConfigReg, ENS_MODE_HP | ENS_MODE_FIFO | ENS_MODE_START |
                               ENS_MODE_MEAS_T | ENS_MODE_MEAS_P)) return -1;

    HAL_Delay(10);
    ens.start_tick = HAL_GetTick();
    return 0;
}

static void ens_service(void)
{
    uint32_t t0 = DWT->CYCCNT;
    uint8_t s[2];                        /* [0] DATA_STAT, [1] FIFO_STAT */

    // Flags in their own transaction, before the data (sec 8.2.16 advice).
    //   PO must be read before the FIFO read, which clears it.
    if (ens_rd(ENS220_deviceStatReg, s, 2))
    {
    	ens.st.bus_errors++;
    	return;
    }

    if (s[0] & ENS_DS_PO)
    {
    	ens.st.overflow_events++;
    }
    if (s[0] & ENS_DS_TO)
    {
    	ens.st.temp_overwrites++;
    }
    if (s[1] & ENS_FS_FF)
    {
    	ens.st.fifo_full_seen++;
    }

    // FP_FILL reads 31 for both 31 and 32 entries; FF tells them apart
    uint32_t n = (s[1] & ENS_FS_FF) ? ENS_FIFO_DEPTH : (uint32_t)(s[1] >> 3);
    if (n > ens.st.peak_fill)
    {
    	ens.st.peak_fill = n;
    }

    if (n > 0)
    {
        if (ens_rd(ENS_R_PRESS_OUT_F, ens.buf, (uint16_t)(n * 3u)))
        {
            ens.st.bus_errors++;
        }
        else
        {
            for (uint32_t i = 0; i < n; i++)
            {
                uint32_t raw = (uint32_t)ens.buf[3*i]
                             | ((uint32_t)ens.buf[3*i + 1] << 8)
                             | ((uint32_t)ens.buf[3*i + 2] << 16);
                if (raw == 0)
                {
                	ens.st.empty_reads++;
                	continue;
                }
                ens.st.received++;
                if (raw < ENS_P_MIN_RAW || raw > ENS_P_MAX_RAW)
                {
                	ens.st.out_of_range++;
                }
                else
                {
                	ens.st.last_pressure_pa = raw / 64u;
                }
            }
        }
    }

    if (s[0] & ENS_DS_TR) {
        uint8_t t[2];
        if (ens_rd(ENS220_tempOutLReg, t, 2)) {
            ens.st.bus_errors++;
        } else {
            uint32_t raw = (uint32_t)t[0] | ((uint32_t)t[1] << 8);
            ens.st.temp_reads++;
            if (raw < ENS_T_MIN_RAW || raw > ENS_T_MAX_RAW) ens.st.temp_out_of_range++;
            else ens.st.last_temp_centi_c = (int32_t)(raw * 100u / 128u) - 27315;
        }
    }

    uint32_t us = (DWT->CYCCNT - t0) / (SystemCoreClock / 1000000u);
    if (us > ens.st.max_service_us) ens.st.max_service_us = us;
}

static int ens_end(ens220_loss_stats_t *out)
{
    ens.st.duration_ms = HAL_GetTick() - ens.start_tick;
    if (ens.st.duration_ms)
        ens.st.rate_hz = (uint32_t)((uint64_t)ens.st.received * 1000u / ens.st.duration_ms);
    if (out) *out = ens.st;

    int err = 0;
    err |= ens_wr(ENS_R_FIFO_CFG, ENS_MODE_HP);          // stop, keep HP
    HAL_Delay(1);
    err |= ens_wr(ENS220_measConfigReg, ens.sv_meas);
    err |= ens_wr(ENS_R_STBY_CFG, ens.sv_stby);
    err |= ens_wr(ENS_R_OVS_CFG,  ens.sv_ovs);
    err |= ens_wr(ENS_R_FIFO_CFG, (uint8_t)((ens.sv_fifo & ~ENS_FIFO_CLEAR) | ENS_FIFO_CLEAR));
    err |= ens_wr(ENS220_modeConfigReg, (uint8_t)(ens.sv_mode & ~ENS_MODE_RESET));
    HAL_Delay(1);

    return err ? -1 : 0;
}

int ENS220_LossTest_Run(uint32_t duration_ms, uint32_t service_period_us,
                        ens220_loss_stats_t *out)
{
    ens_dwt_init();
    if (ens_begin() != 0) {
        (void)ens_end(NULL);
        return -1;
    }

    const uint32_t step = service_period_us * (SystemCoreClock / 1000000u);
    uint32_t next = DWT->CYCCNT;
    uint32_t next_id = ens.start_tick + 250u;

    while ((HAL_GetTick() - ens.start_tick) < duration_ms) {
        if ((int32_t)(DWT->CYCCNT - next) >= 0) {
            next += step;
            ens_service();
        }
        if ((int32_t)(HAL_GetTick() - next_id) >= 0) {
            next_id += 250u;
            if (ENS220_checkChipID() != 1) ens.st.partid_fail++;
        }
    }
    ens_service();

    return ens_end(out);
}
