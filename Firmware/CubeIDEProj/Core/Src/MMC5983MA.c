#include <stdio.h>
#include <stdint.h>
#include "MMC5983MA.h"
#include "main.h"
#include "stm32h7xx_hal_i2c.h"

#define MMC_TEST_I2C           hi2c4
extern I2C_HandleTypeDef MMC_TEST_I2C;
#define MMC_TEST_RESTORE()     ((void)MMC5983MA_init())
#define MMC_I2C_ADDR           (0x30u << 1)
#define MMC_I2C_TIMEOUT_MS     10u

//------------------------- Init FUNCTIONS -------------------------

int MMC5983MA_init(void)
{
    if (MMC5983MA_checkChipID() != 1) return -1;

	HAL_Delay(10);

    if (MMC5983MA_SoftReset() != 0) return -1;

	HAL_Delay(10);

    if (MMC5983MA_checkChipID() != 1) return -1;

	HAL_Delay(10);

    if (MMC5983MA_Config() != 0) return -1;

	return 0;
}

//This function is for verifying the Mag is connected and transmitting data
int MMC5983MA_checkChipID( void )
{
	uint8_t chipIDRecieved = 0;
	chipIDRecieved = MMC5983MA_read8( MMC5983MA_CHIPID ) & 0xFF;

	if( chipIDRecieved == 0x30 )
    {
        return 1;
    }
    else if( chipIDRecieved != 0 )
    {
		//doesn't match 0x30, number got from pg 16 user Manual
	    printf("Unexpected Chip ID: 0x%02X\n", chipIDRecieved);
		return -1;
	}

	return 0;
}

int MMC5983MA_SoftReset(void)
{
	//Set bit 7 of CTRL1 Reg to 1 wait 10ms
	uint8_t buffer = 0;
	buffer = MMC5983MA_read8(MMC5983MA_CTRL1) & 0xFF;

	buffer |= 0x80;

	MMC5983MA_write8(MMC5983MA_CTRL1, buffer);

	HAL_Delay(20);

	return 0;
}

int MMC5983MA_Config(void)
{
	//1000Hz Freq, Continuous Mode, 75 periodic sets per measurement
	MMC5983MA_write8(MMC5983MA_CTRL2, 0x2F);

	HAL_Delay(20);

	return 0;
}

int MMC5983MA_startMeas(void)
{
	uint8_t buffer = 0;
	buffer = MMC5983MA_read8(MMC5983MA_CTRL0) & 0xFF;

	buffer |= 0x01;

	MMC5983MA_write8(MMC5983MA_CTRL0, buffer);

	HAL_Delay(20);

	int timeout = 0;

	while(timeout < 2000)
	{
		if(MMC5983MA_read8(MMC5983MA_STATUS) & 0x01)
		{
			return 0;
		}
	}

	return -1;
}

//------------------------- Data Reading Functions -------------------------
int MMC5983MA_ReadXYZ(int32_t *x, int32_t *y, int32_t *z)
{
    uint8_t buffer[7];

    // Read X0, X1, Y0, Y1, Z0, Z1, XYZ2
    if (MMC5983MA_ReadBytes(MMC5983MA_I2C_ADDR, XOUT_MSB, buffer, 7) != 0)
    {
        printf("XYZ Read Error\n");
        return -1;
    }

    // Raw assembly (18-bit unsigned)
    int32_t x_raw = ((int32_t)buffer[0] << 10) |
                    ((int32_t)buffer[1] << 2)  |
                    ((buffer[6] >> 6) & 0x03);

    int32_t y_raw = ((int32_t)buffer[2] << 10) |
                    ((int32_t)buffer[3] << 2)  |
                    ((buffer[6] >> 4) & 0x03);

    int32_t z_raw = ((int32_t)buffer[4] << 10) |
                    ((int32_t)buffer[5] << 2)  |
                    ((buffer[6] >> 2) & 0x03);

    // Datasheet says output is unsigned with midpoint offset
    x_raw -= 131072;
    y_raw -= 131072;
    z_raw -= 131072;

    *x = x_raw;
    *y = y_raw;
    *z = z_raw;

    return 0;
}

float MMC5983MA_RawToGauss(int32_t raw)
{
    return (float)raw / 16384.0f;
}

float MMC5983MA_RawTo_uT(int32_t raw)
{
    return ((float)raw / 16384.0f) * 100.0f;
}

int MMC5983MA_ReadXYZ_uT(float *x, float *y, float *z)
{
    int32_t x_raw, y_raw, z_raw;

    if (MMC5983MA_ReadXYZ(&x_raw, &y_raw, &z_raw) != 0)
        return -1;

    *x = (float)x_raw / 16384.0f * 100.0f;
    *y = (float)y_raw / 16384.0f * 100.0f;
    *z = (float)z_raw / 16384.0f * 100.0f;

    return 0;
}

float MMC5983MA_getHeading( void )
{
	  float x,y,z, magnitude, heading;
	  if (MMC5983MA_ReadXYZ_uT( &x,  &y,  &z) != 0)
	  {
		  return -1;
	  }

	   magnitude = sqrtf(x*x + y*y + z*z);
	   heading = atan2f(y, x) * (180.0f / M_PI);

	  if (heading < 0)
	      heading += 360.0f;

	  return heading;
}
//------------------------- I2C FUNCTIONS -------------------------

int MMC5983MA_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Read(&hi2c4, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                         pData, size, HAL_30S_DELAY) == HAL_OK)
        return 0;
    return -1;
}

int MMC5983MA_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&hi2c4, devAddr << 1, regAddr, I2C_MEMADD_SIZE_8BIT,
                          pData, size, HAL_MAX_DELAY) == HAL_OK)
        return 0;
    return -1;
}

void MMC5983MA_write8(uint8_t reg, uint8_t value)
{
    if (MMC5983MA_WriteBytes(MMC5983MA_I2C_ADDR, reg, &value, 1) != 0) {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

uint8_t MMC5983MA_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (MMC5983MA_ReadBytes(MMC5983MA_I2C_ADDR, reg, &val, 1) != 0) {
        printf("I2C Read Error at reg 0x%02X\n", reg);
    }
    return val;
}


//------------------------- Testing -------------------------
static struct {
    int32_t  offset[3];
    uint32_t prev[3];
    int      have_prev;
    uint32_t run;
    mmc_loss_stats_t st;
} mmc;

static int mmc_rd(uint8_t reg, uint8_t *p, uint16_t n)
{
    return (HAL_I2C_Mem_Read(&MMC_TEST_I2C, MMC_I2C_ADDR, reg,
                             I2C_MEMADD_SIZE_8BIT, p, n, MMC_I2C_TIMEOUT_MS) == HAL_OK) ? 0 : -1;
}

static int mmc_wr(uint8_t reg, uint8_t v)
{
    return (HAL_I2C_Mem_Write(&MMC_TEST_I2C, MMC_I2C_ADDR, reg,
                              I2C_MEMADD_SIZE_8BIT, &v, 1, MMC_I2C_TIMEOUT_MS) == HAL_OK) ? 0 : -1;
}

static void mmc_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

// Wait for a status bit. 0 = set, -1 = bus error, -2 = timeout
static int mmc_wait(uint8_t bit)
{
    uint32_t t0 = HAL_GetTick();
    uint8_t st;

    for (;;) {
        if (mmc_rd(MMC5983MA_STATUS, &st, 1)) return -1;
        if (st & bit) return 0;
        if ((HAL_GetTick() - t0) > MMC_MEAS_TIMEOUT_MS) return -2;
    }
}

// One single-shot measurement. 0 = OK, -1 = bus error, -2 = timeout (lost)
static int mmc_measure(uint32_t xyz[3])
{
    uint8_t b[7];

    if (mmc_wr(MMC5983MA_CTRL0, MMC_CTRL0_TM_M)) return -1;

    int r = mmc_wait(MMC_ST_MEAS_M_DONE);
    if (r) return r;

    if (mmc_rd(XOUT_MSB, b, 7)) return -1;

    xyz[0] = ((uint32_t)b[0] << 10) | ((uint32_t)b[1] << 2) | ((b[6] >> 6) & 0x3u);
    xyz[1] = ((uint32_t)b[2] << 10) | ((uint32_t)b[3] << 2) | ((b[6] >> 4) & 0x3u);
    xyz[2] = ((uint32_t)b[4] << 10) | ((uint32_t)b[5] << 2) | ((b[6] >> 2) & 0x3u);
    return 0;
}

static int32_t counts_to_mG(int32_t counts)
{
    return (int32_t)((int64_t)counts * 1000 / MMC_COUNTS_PER_G);
}

static void mmc_setreset_check(void)
{
    uint32_t s[3], r[3];

    if (mmc_wr(MMC5983MA_CTRL0, MMC_CTRL0_SET))
    {
    	mmc.st.bus_errors++;
    	return;
    }
    HAL_Delay(1);
    if (mmc_measure(s) != 0)
    {
    	mmc.st.bus_errors++;
    	return;
    }
    if (mmc_wr(MMC5983MA_CTRL0, MMC_CTRL0_RESET))
    {
    	mmc.st.bus_errors++;
    	return;
    }
    HAL_Delay(1);
    if (mmc_measure(r) != 0)
    {
    	mmc.st.bus_errors++;
    	return;
    }

    float sum_sq = 0.0f;
    for (int i = 0; i < 3; i++) {
        int32_t h_counts = ((int32_t)s[i] - (int32_t)r[i]) / 2;
        mmc.offset[i]    = ((int32_t)s[i] + (int32_t)r[i]) / 2;
        float h_mG = (float)counts_to_mG(h_counts);
        sum_sq += h_mG * h_mG;
    }
    mmc.st.field_mG     = (uint32_t)sqrtf(sum_sq);
    mmc.st.setreset_ran = 1;
}

static void mmc_read_temp(void)
{
    uint8_t t;

    if (mmc_wr(MMC5983MA_CTRL0, MMC_CTRL0_TM_T)) { mmc.st.bus_errors++; return; }
    if (mmc_wait(MMC_ST_MEAS_T_DONE) != 0)   { mmc.st.bus_errors++; return; }
    if (mmc_rd(TEMP_OUT, &t, 1))           { mmc.st.bus_errors++; return; }

    mmc.st.temp_deci_c = -750 + (int32_t)t * 8;
    mmc.st.temp_ran    = 1;
}

static void mmc_sample(void)
{
    uint32_t xyz[3];
    uint32_t t0 = DWT->CYCCNT;

    mmc.st.triggered++;
    int r = mmc_measure(xyz);

    if (r == -2) { mmc.st.timeouts++;   return; }
    if (r != 0)  { mmc.st.bus_errors++; return; }

    uint32_t us = (DWT->CYCCNT - t0) / (SystemCoreClock / 1000000u);
    if (us > mmc.st.max_meas_us) mmc.st.max_meas_us = us;

    mmc.st.received++;

    for (int i = 0; i < 3; i++) {
        if (xyz[i] == 0u || xyz[i] >= MMC_FULL_SCALE) { mmc.st.saturated++; break; }
    }

    if (mmc.have_prev && memcmp(xyz, mmc.prev, sizeof(xyz)) == 0) {
        mmc.st.repeats++;
        mmc.run++;
    } else {
        mmc.run = 1;
    }
    if (mmc.run > mmc.st.max_identical_run) mmc.st.max_identical_run = mmc.run;

    memcpy(mmc.prev, xyz, sizeof(xyz));
    mmc.have_prev = 1;

    for (int i = 0; i < 3; i++) {
        int32_t off = mmc.st.setreset_ran ? mmc.offset[i] : MMC_NULL_COUNTS;
        mmc.st.last_mG[i] = counts_to_mG((int32_t)xyz[i] - off);
    }
}

int MMC5983MA_LossTest_Run(uint32_t duration_ms, mmc_loss_stats_t *out)
{
    memset(&mmc, 0, sizeof(mmc));
    mmc_dwt_init();

    // Continuous mode off, 4 ms single-shot measurements
    if (mmc_wr(MMC5983MA_CTRL2, 0x00) || mmc_wr(MMC5983MA_CTRL1, MMC_CTRL1_BW_4MS)) {
        MMC_TEST_RESTORE();
        return -1;
    }
    HAL_Delay(10);

    mmc_read_temp();
    mmc_setreset_check();


    if (mmc_wr(MMC5983MA_CTRL0, MMC_CTRL0_SET)) mmc.st.bus_errors++;
    HAL_Delay(1);

    uint32_t start   = HAL_GetTick();
    uint32_t next_id = start + 250u;

    while ((HAL_GetTick() - start) < duration_ms) {
        mmc_sample();

        if ((int32_t)(HAL_GetTick() - next_id) >= 0) {
            next_id += 250u;
            if (MMC5983MA_checkChipID() != 1) mmc.st.partid_fail++;
        }
    }

    mmc.st.duration_ms = HAL_GetTick() - start;
    if (mmc.st.duration_ms)
        mmc.st.rate_hz = (uint32_t)((uint64_t)mmc.st.received * 1000u / mmc.st.duration_ms);
    if (out) *out = mmc.st;

    MMC_TEST_RESTORE();
    return 0;
}
