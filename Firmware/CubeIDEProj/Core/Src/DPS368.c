/*
 * DPS368.c
 *
 *  Infineon DPS368 barometric pressure / temperature sensor (board revB).
 *  Replaces ENS220.c. Section/table numbers refer to the DPS368 datasheet v1.1.
 *
 *  Main differences from the ENS220:
 *   - Raw readings are NOT in physical units. Each part has factory calibration
 *     coefficients (0x10..0x21) that must be read once and applied (sec 4.9).
 *   - Pressure compensation needs a recent raw temperature, so temperature
 *     must be measured too (the driver caches the last one).
 *   - Data registers are 24-bit two's complement, MSB first (B2, B1, B0).
 *   - FIFO holds P and T mixed; LSB = 1 marks pressure, 0 temperature.
 *     There is no fill counter: read 3 bytes at a time until 0x800000.
 *   - When the FIFO is full it STOPS recording (no overwrite, no overflow flag).
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "DPS368.h"
#include "main.h"

/* Scale factors kP / kT by oversampling setting (Table 9) */
static const float s_scale[8] = {
    524288.0f, 1572864.0f, 3670016.0f, 7864320.0f,
    253952.0f, 516096.0f, 1040384.0f, 2088960.0f
};

static struct {
    int32_t c0, c1, c00, c10, c01, c11, c20, c21, c30;
    float   kP, kT;
    uint8_t tmp_ext;      /* TMP_EXT bit matching the coefficient source */
    uint8_t coef_valid;
    float   last_tsc;     /* last scaled raw temperature, for pressure compensation */
    uint8_t have_tsc;
} dps;

/* --------------- Helpers --------------- */

static int32_t dps_sext(uint32_t v, unsigned bits)
{
    int32_t r = (int32_t)v;
    if (v & (1u << (bits - 1u)))
        r -= (int32_t)(1u << bits);
    return r;
}

static void dps_updateScale(uint8_t prs_cfg, uint8_t tmp_cfg)
{
    dps.kP = s_scale[prs_cfg & 0x07];
    dps.kT = s_scale[tmp_cfg & 0x07];
}

/* sec 4.9.2: Tcomp = c0*0.5 + c1*Traw_sc. Also caches Traw_sc for pressure. */
static float dps_compTemp(int32_t traw)
{
    float tsc = (float)traw / dps.kT;
    dps.last_tsc = tsc;
    dps.have_tsc = 1;
    return (float)dps.c0 * 0.5f + (float)dps.c1 * tsc;
}

/* sec 4.9.1 */
static float dps_compPressure(int32_t praw, float tsc)
{
    float psc = (float)praw / dps.kP;
    return (float)dps.c00
         + psc * ((float)dps.c10 + psc * ((float)dps.c20 + psc * (float)dps.c30))
         + tsc * (float)dps.c01
         + tsc * psc * ((float)dps.c11 + psc * (float)dps.c21);
}

static uint32_t dps_be24(const uint8_t *b)
{
    return ((uint32_t)b[0] << 16) | ((uint32_t)b[1] << 8) | (uint32_t)b[2];
}

/* Wait for MEAS_CFG bits to be set; registers may NACK during start-up, so stay quiet */
static int dps_waitBits(uint8_t mask, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t v = 0;
    do {
        if (DPS368_ReadBytes(DPS368_I2C_ADDR, DPS368_MEAS_CFG_REG, &v, 1) == 1 &&
            (v & mask) == mask)
            return 0;
    } while ((HAL_GetTick() - start) < timeout_ms);
    return -1;
}

/* --------------- Low level --------------- */

int DPS368_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    switch (HAL_I2C_Mem_Read(&DPS368_I2C, (uint16_t)(devAddr << 1), regAddr,
                             I2C_MEMADD_SIZE_8BIT, pData, size, DPS368_I2C_TIMEOUT_MS))
    {
        case HAL_OK:   return 1;
        case HAL_BUSY: return -1;
        default:       return 0;
    }
}

int DPS368_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    if (HAL_I2C_Mem_Write(&DPS368_I2C, (uint16_t)(devAddr << 1), regAddr,
                          I2C_MEMADD_SIZE_8BIT, pData, size, DPS368_I2C_TIMEOUT_MS) == HAL_OK)
        return 0;
    return -1;
}

void DPS368_write8(uint8_t reg, uint8_t value)
{
    if (DPS368_WriteBytes(DPS368_I2C_ADDR, reg, &value, 1) != 0) {
        printf("I2C Write Error at reg 0x%02X\n", reg);
    }
}

uint8_t DPS368_read8(uint8_t reg)
{
    uint8_t val = 0;
    int r = DPS368_ReadBytes(DPS368_I2C_ADDR, reg, &val, 1);   /* one transaction only */
    if (r == 0)
        printf("I2C Read Error at reg 0x%02X\n", reg);
    else if (r == -1)
        printf("Peripheral currently locked\n");
    return val;
}

/* --------------- Driver --------------- */

int DPS368_init(void)
{
    if (DPS368_checkChipID() != 1) return -1;

    if (DPS368_softReset() != 0) return -1;

    if (DPS368_readCoefficients() != 0) return -1;

    if (DPS368_measConfig() != 0) return -1;

    /* Background mode, continuous pressure + temperature */
    DPS368_write8(DPS368_MEAS_CFG_REG, DPS368_MODE_BG_ALL);

    return 0;
}

int DPS368_softReset(void)
{
    /* sec 8.9: write 1001 to SOFT_RST; runs the same sequence as power-on reset */
    DPS368_write8(DPS368_RESET_REG, DPS368_RESET_SOFT);
    dps.coef_valid = 0;
    dps.have_tsc = 0;
    HAL_Delay(2);

    /* sec 3.6: SENSOR_RDY within 12 ms, COEF_RDY within 40 ms */
    if (dps_waitBits(DPS368_MEAS_SENSOR_RDY | DPS368_MEAS_COEF_RDY, DPS368_STARTUP_TIMEOUT_MS) != 0) {
        printf("DPS368 not ready after reset\n");
        return -1;
    }
    return 0;
}

int DPS368_readCoefficients(void)
{
    uint8_t b[DPS368_COEF_LEN];

    if (dps_waitBits(DPS368_MEAS_COEF_RDY, DPS368_STARTUP_TIMEOUT_MS) != 0) {
        printf("DPS368 coefficients not ready\n");
        return -1;
    }
    if (DPS368_ReadBytes(DPS368_I2C_ADDR, DPS368_COEF_REG, b, DPS368_COEF_LEN) != 1) {
        printf("DPS368 coefficient read failed\n");
        return -1;
    }

    /* Table 18 */
    dps.c0  = dps_sext(((uint32_t)b[0] << 4) | (b[1] >> 4), 12);
    dps.c1  = dps_sext(((uint32_t)(b[1] & 0x0F) << 8) | b[2], 12);
    dps.c00 = dps_sext(((uint32_t)b[3] << 12) | ((uint32_t)b[4] << 4) | (b[5] >> 4), 20);
    dps.c10 = dps_sext(((uint32_t)(b[5] & 0x0F) << 16) | ((uint32_t)b[6] << 8) | b[7], 20);
    dps.c01 = dps_sext(((uint32_t)b[8]  << 8) | b[9],  16);
    dps.c11 = dps_sext(((uint32_t)b[10] << 8) | b[11], 16);
    dps.c20 = dps_sext(((uint32_t)b[12] << 8) | b[13], 16);
    dps.c21 = dps_sext(((uint32_t)b[14] << 8) | b[15], 16);
    dps.c30 = dps_sext(((uint32_t)b[16] << 8) | b[17], 16);

    /* sec 8.12: use the same temperature sensor the coefficients were made with */
    dps.tmp_ext = (DPS368_read8(DPS368_COEF_SRCE_REG) & 0x80) ? DPS368_TMP_EXT : 0;

    dps.coef_valid = 1;
    return 0;
}

int DPS368_measConfig(void)
{
    uint8_t prs = DPS368_CFG(DPS368_P_RATE, DPS368_P_PRC);
    uint8_t tmp = (uint8_t)(DPS368_CFG(DPS368_T_RATE, DPS368_T_PRC) | dps.tmp_ext);

    DPS368_write8(DPS368_PRS_CFG_REG, prs);
    DPS368_write8(DPS368_TMP_CFG_REG, tmp);

    /* Result shift must be set when oversampling > 8x (sec 8.6); keep the other bits */
    uint8_t cfg = DPS368_read8(DPS368_CFG_REG);
    cfg &= (uint8_t)~(DPS368_CFG_P_SHIFT | DPS368_CFG_T_SHIFT | DPS368_CFG_FIFO_EN);
    if (DPS368_P_PRC > DPS368_PRC_8X) cfg |= DPS368_CFG_P_SHIFT;
    if (DPS368_T_PRC > DPS368_PRC_8X) cfg |= DPS368_CFG_T_SHIFT;
    DPS368_write8(DPS368_CFG_REG, cfg);

    dps_updateScale(prs, tmp);
    return 0;
}

float DPS368_readTemp_poll(void)
{
    uint32_t start = HAL_GetTick();

    while (!(DPS368_read8(DPS368_MEAS_CFG_REG) & DPS368_MEAS_TMP_RDY)) {
        if ((HAL_GetTick() - start) >= DPS368_POLL_TIMEOUT_MS) {
            printf("DPS368 Read Temp Timed out\n");
            return -1;
        }
    }

    uint8_t b[3];
    if (DPS368_ReadBytes(DPS368_I2C_ADDR, DPS368_TMP_B2_REG, b, 3) != 1) {
        printf("DPS368 temp read failed\n");
        return -1;
    }

    /* Tcomp in deg C (sec 4.9.2) */
    return dps_compTemp(dps_sext(dps_be24(b), 24));
}

float DPS368_readPressure_poll(void)
{
    uint32_t start = HAL_GetTick();

    while (!(DPS368_read8(DPS368_MEAS_CFG_REG) & DPS368_MEAS_PRS_RDY)) {
        if ((HAL_GetTick() - start) >= DPS368_POLL_TIMEOUT_MS) {
            printf("Read Pressure Timed out\n");
            return -1;
        }
    }

    uint8_t b[3];
    if (DPS368_ReadBytes(DPS368_I2C_ADDR, DPS368_PRS_B2_REG, b, 3) != 1) {
        printf("DPS368 pressure read failed\n");
        return -1;
    }

    /* Need a temperature for compensation; if none cached, use the temp result register */
    if (!dps.have_tsc) {
        uint8_t t[3];
        if (DPS368_ReadBytes(DPS368_I2C_ADDR, DPS368_TMP_B2_REG, t, 3) != 1) {
            printf("DPS368 temp read failed\n");
            return -1;
        }
        (void)dps_compTemp(dps_sext(dps_be24(t), 24));
    }

    /* Pcomp in Pa (sec 4.9.1) */
    return dps_compPressure(dps_sext(dps_be24(b), 24), dps.last_tsc);
}

/* Product and revision ID (sec 8.10): 1 = match, -1 = wrong ID, 0 = read 0 / bus error */
int DPS368_checkChipID(void)
{
    uint8_t id = DPS368_read8(DPS368_ID_REG);

    if (id == DPS368_PRODUCT_ID)
        return 1;
    else if (id != 0) {
        printf("Unexpected DPS368 Product ID: 0x%02X\n", id);
        return -1;
    }
    return 0;
}

/* Command mode (sec 4.1): one measurement, then the sensor returns to standby.
 * For a full reading: startOneShot(CMD_TMP); readTemp_poll();
 *                     startOneShot(CMD_PRS); readPressure_poll();          */
int DPS368_startOneShot(uint8_t mode)
{
    if (mode != DPS368_MODE_CMD_PRS && mode != DPS368_MODE_CMD_TMP)
        return -1;

    /* Leave background mode first (command mode is entered from standby) */
    if (DPS368_WriteBytes(DPS368_I2C_ADDR, DPS368_MEAS_CFG_REG, (uint8_t[]){DPS368_MODE_STANDBY}, 1) != 0)
        return -1;
    if (DPS368_WriteBytes(DPS368_I2C_ADDR, DPS368_MEAS_CFG_REG, &mode, 1) != 0)
        return -1;
    return 0;
}

void DPS368_readAll(BaroData_t *out)
{
    float temp, pressure;

    // Read temperature first so the pressure uses the newest one
    temp = DPS368_readTemp_poll();

    // read pressure
    pressure = DPS368_readPressure_poll();

    if (out) {
        out->temp = temp;
        out->pressure = pressure;
        out->tick = HAL_GetTick();
    }
}

// --------------- TESTING ---------------

static struct {
    uint8_t  sv_prs, sv_tmp, sv_meas, sv_cfg;
    uint8_t  have_t;
    float    tsc;
    uint32_t start_tick;
    dps368_loss_stats_t st;
} lt;

static int lt_rd(uint8_t reg, uint8_t *p, uint16_t n)
{
    return (DPS368_ReadBytes(DPS368_I2C_ADDR, reg, p, n) == 1) ? 0 : -1;
}

static int lt_wr(uint8_t reg, uint8_t v)
{
    return DPS368_WriteBytes(DPS368_I2C_ADDR, reg, &v, 1);
}

static void lt_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static int lt_begin(void)
{
    memset(&lt, 0, sizeof(lt));

    if (!dps.coef_valid && DPS368_readCoefficients() != 0) return -1;

    if (lt_rd(DPS368_PRS_CFG_REG,  &lt.sv_prs,  1) ||
        lt_rd(DPS368_TMP_CFG_REG,  &lt.sv_tmp,  1) ||
        lt_rd(DPS368_MEAS_CFG_REG, &lt.sv_meas, 1) ||
        lt_rd(DPS368_CFG_REG,      &lt.sv_cfg,  1))
        return -1;

    // Stop, then empty the FIFO
    if (lt_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_STANDBY)) return -1;
    HAL_Delay(5);
    if (lt_wr(DPS368_RESET_REG, DPS368_RESET_FIFO_FLUSH)) return -1;

    // Fastest rate: P and T both 128 Hz, single oversampling (no shift needed).
    //   128 * 3.6 ms * 2 = 922 ms < 1 s (sec 4.4)
    uint8_t prs = DPS368_CFG(DPS368_RATE_128HZ, DPS368_PRC_1X);
    uint8_t tmp = (uint8_t)(DPS368_CFG(DPS368_RATE_128HZ, DPS368_PRC_1X) | dps.tmp_ext);
    if (lt_wr(DPS368_PRS_CFG_REG, prs)) return -1;
    if (lt_wr(DPS368_TMP_CFG_REG, tmp)) return -1;
    dps_updateScale(prs, tmp);

    uint8_t cfg = lt.sv_cfg;
    cfg &= (uint8_t)~(DPS368_CFG_P_SHIFT | DPS368_CFG_T_SHIFT);
    cfg |= DPS368_CFG_FIFO_EN;
    if (lt_wr(DPS368_CFG_REG, cfg)) return -1;

    // Background, continuous P + T
    if (lt_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_BG_ALL)) return -1;

    lt.start_tick = HAL_GetTick();
    return 0;
}

static void lt_service(void)
{
    uint32_t t0 = DWT->CYCCNT;
    uint8_t fs;

    if (lt_rd(DPS368_FIFO_STS_REG, &fs, 1)) {
        lt.st.bus_errors++;
        return;
    }

    // Full = the sensor has stopped recording; anything measured from now until
    // this drain frees space is lost (sec 4.8)
    if (fs & DPS368_FIFO_FULL) {
        lt.st.overflow_events++;
    }

    uint32_t n = 0;
    if (!(fs & DPS368_FIFO_EMPTY)) {
        // No fill count: each 3-byte read of PRS_B2..B0 pops one entry,
        // 0x800000 means empty. At most 32 entries.
        for (uint32_t i = 0; i < DPS368_FIFO_DEPTH; i++) {
            uint8_t b[3];
            if (lt_rd(DPS368_PRS_B2_REG, b, 3)) {
                lt.st.bus_errors++;
                break;
            }
            uint32_t raw = dps_be24(b);
            if (raw == DPS368_FIFO_EMPTY_WORD) {
                if (n == 0) lt.st.empty_reads++;   // status said data, got none
                break;
            }
            n++;

            int32_t v = dps_sext(raw, 24);
            if (raw & 1u) {
                // pressure
                lt.st.received++;
                if (!lt.have_t) continue;          // no temperature yet to compensate with
                float p = dps_compPressure(v, lt.tsc);
                if (p < DPS368_P_MIN_PA || p > DPS368_P_MAX_PA)
                    lt.st.out_of_range++;
                else
                    lt.st.last_pressure_pa = (uint32_t)(p + 0.5f);
            } else {
                // temperature
                lt.st.temp_reads++;
                float t = dps_compTemp(v);
                lt.tsc = dps.last_tsc;
                lt.have_t = 1;
                if (t < DPS368_T_MIN_C || t > DPS368_T_MAX_C)
                    lt.st.temp_out_of_range++;
                else
                    lt.st.last_temp_centi_c = (int32_t)(t * 100.0f + (t >= 0 ? 0.5f : -0.5f));
            }
        }
    }

    if (n > lt.st.peak_fill) lt.st.peak_fill = n;

    uint32_t us = (DWT->CYCCNT - t0) / (SystemCoreClock / 1000000u);
    if (us > lt.st.max_service_us) lt.st.max_service_us = us;
}

static int lt_end(dps368_loss_stats_t *out)
{
    lt.st.duration_ms = HAL_GetTick() - lt.start_tick;
    lt.st.expected = (uint32_t)((uint64_t)DPS368_TEST_NOMINAL_HZ * lt.st.duration_ms / 1000u);
    if (lt.st.duration_ms)
        lt.st.rate_hz = (uint32_t)((uint64_t)lt.st.received * 1000u / lt.st.duration_ms);
    if (out) *out = lt.st;

    int err = 0;
    err |= lt_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_STANDBY);       // stop
    HAL_Delay(5);
    err |= lt_wr(DPS368_RESET_REG, DPS368_RESET_FIFO_FLUSH);
    err |= lt_wr(DPS368_CFG_REG,     lt.sv_cfg);
    err |= lt_wr(DPS368_PRS_CFG_REG, lt.sv_prs);
    err |= lt_wr(DPS368_TMP_CFG_REG, lt.sv_tmp);
    dps_updateScale(lt.sv_prs, lt.sv_tmp);
    dps.have_tsc = 0;   // cached temperature was scaled with the test's kT

    // Only restart background mode; never re-trigger a one-shot command
    uint8_t ctrl = lt.sv_meas & DPS368_MEAS_CTRL_MASK;
    if (ctrl >= DPS368_MODE_BG_PRS)
        err |= lt_wr(DPS368_MEAS_CFG_REG, ctrl);

    return err ? -1 : 0;
}

int DPS368_LossTest_Run(uint32_t duration_ms, uint32_t service_period_us,
                        dps368_loss_stats_t *out)
{
    lt_dwt_init();
    if (lt_begin() != 0) {
        (void)lt_end(NULL);
        return -1;
    }

    const uint32_t step = service_period_us * (SystemCoreClock / 1000000u);
    uint32_t next = DWT->CYCCNT;
    uint32_t next_id = lt.start_tick + 250u;

    while ((HAL_GetTick() - lt.start_tick) < duration_ms) {
        if ((int32_t)(DWT->CYCCNT - next) >= 0) {
            next += step;
            lt_service();
        }
        if ((int32_t)(HAL_GetTick() - next_id) >= 0) {
            next_id += 250u;
            if (DPS368_checkChipID() != 1) lt.st.partid_fail++;
        }
    }
    lt_service();

    return lt_end(out);
}
