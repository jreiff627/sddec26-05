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
 *     There is no fill counter: read 3 bytes at a time while FIFO_STS says not empty.
 *   - When the FIFO is full it STOPS recording (no overwrite, no overflow flag).
 *
 *  Thread safety (FreeRTOS / CMSIS-RTOS2):
 *   BaroTask, PeripheralCheck and the unit test all use this driver. Every public
 *   function holds a recursive bus mutex for its whole operation, so a multi-step
 *   operation (a poll-then-read, a re-init, the 1 s loss test) can't be interleaved
 *   with another task's I2C traffic. Before the scheduler starts (DPS368_init() in
 *   main) the lock is skipped. Waits use osDelay() once the scheduler is running.
 */

#include <stdint.h>
#include <string.h>
#include "DPS368.h"
#include "main.h"
#include "cmsis_os.h"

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

/* --------------- RTOS helpers --------------- */

static osMutexId_t s_bus_mutex;

static const osMutexAttr_t s_bus_mutex_attr = {
    .name      = "dps368_bus",
    .attr_bits = osMutexRecursive | osMutexPrioInherit,
};

static int dps_rtos_running(void)
{
    return osKernelGetState() == osKernelRunning;
}

/* 1 = taken, 0 = no RTOS yet (nothing to take), -1 = timed out */
static int dps_lock(void)
{
    if (!dps_rtos_running())
        return 0;

    if (s_bus_mutex == NULL) {
        osKernelLock();                       /* create exactly once */
        if (s_bus_mutex == NULL)
            s_bus_mutex = osMutexNew(&s_bus_mutex_attr);
        osKernelUnlock();
        if (s_bus_mutex == NULL)
            return -1;
    }
    return (osMutexAcquire(s_bus_mutex, DPS368_LOCK_TIMEOUT_MS) == osOK) ? 1 : -1;
}

static void dps_unlock(int taken)
{
    if (taken == 1)
        (void)osMutexRelease(s_bus_mutex);
}

/* Blocking delay: yields to other tasks when the scheduler is running */
static void dps_delay(uint32_t ms)
{
    if (dps_rtos_running())
        osDelay(ms);
    else
        HAL_Delay(ms);
}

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

/* --------------- Low level --------------- */

/* 1 = ok, -1 = HAL busy, 0 = error (also returned if the bus lock times out) */
int DPS368_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    int lk = dps_lock();
    if (lk < 0) return -1;

    int r;
    switch (HAL_I2C_Mem_Read(&DPS368_I2C, (uint16_t)(devAddr << 1), regAddr,
                             I2C_MEMADD_SIZE_8BIT, pData, size, DPS368_I2C_TIMEOUT_MS))
    {
        case HAL_OK:   r = 1;  break;
        case HAL_BUSY: r = -1; break;
        default:       r = 0;  break;
    }
    dps_unlock(lk);
    return r;
}

/* 0 = ok, -1 = error */
int DPS368_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size)
{
    int lk = dps_lock();
    if (lk < 0) return -1;

    int r = (HAL_I2C_Mem_Write(&DPS368_I2C, (uint16_t)(devAddr << 1), regAddr,
                               I2C_MEMADD_SIZE_8BIT, pData, size, DPS368_I2C_TIMEOUT_MS) == HAL_OK) ? 0 : -1;
    dps_unlock(lk);
    return r;
}

void DPS368_write8(uint8_t reg, uint8_t value)
{
    (void)DPS368_WriteBytes(DPS368_I2C_ADDR, reg, &value, 1);
}

/* Returns 0 on any read error */
uint8_t DPS368_read8(uint8_t reg)
{
    uint8_t val = 0;
    if (DPS368_ReadBytes(DPS368_I2C_ADDR, reg, &val, 1) != 1)
        val = 0;
    return val;
}

static int dps_wr(uint8_t reg, uint8_t v)
{
    return DPS368_WriteBytes(DPS368_I2C_ADDR, reg, &v, 1);
}

static int dps_rd(uint8_t reg, uint8_t *p, uint16_t n)
{
    return (DPS368_ReadBytes(DPS368_I2C_ADDR, reg, p, n) == 1) ? 0 : -1;
}

/* Wait for MEAS_CFG bits to be set; registers may NACK during start-up, so keep trying */
static int dps_waitBits(uint8_t mask, uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    uint8_t v = 0;
    for (;;) {
        if (dps_rd(DPS368_MEAS_CFG_REG, &v, 1) == 0 && (v & mask) == mask)
            return 0;
        if ((HAL_GetTick() - start) >= timeout_ms)
            return -1;
        dps_delay(1);
    }
}

/* Wait for a MEAS_CFG ready flag. 0 = set, -1 = timeout, -2 = bus error.
 * Gives up on the first I2C failure instead of retrying until the timeout. */
static int dps_pollFlag(uint8_t mask)
{
    uint32_t start = HAL_GetTick();
    uint8_t v;
    for (;;) {
        if (dps_rd(DPS368_MEAS_CFG_REG, &v, 1) != 0)
            return -2;
        if (v & mask)
            return 0;
        if ((HAL_GetTick() - start) >= DPS368_POLL_TIMEOUT_MS)
            return -1;
        dps_delay(1);
    }
}

/* --------------- Driver --------------- */

int DPS368_init(void)
{
    int lk = dps_lock();
    if (lk < 0) return -1;

    int r = -1;
    if (DPS368_checkChipID() == 1 &&
        DPS368_softReset() == 0 &&
        DPS368_readCoefficients() == 0 &&
        DPS368_measConfig() == 0 &&
        dps_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_BG_ALL) == 0)   /* continuous P + T */
        r = 0;

    dps_unlock(lk);
    return r;
}

int DPS368_softReset(void)
{
    int lk = dps_lock();
    if (lk < 0) return -1;

    /* sec 8.9: write 1001 to SOFT_RST; runs the same sequence as power-on reset
     * (FIFO off, all config back to defaults) */
    (void)dps_wr(DPS368_RESET_REG, DPS368_RESET_SOFT);
    dps.coef_valid = 0;
    dps.have_tsc = 0;
    dps_delay(2);

    /* sec 3.6: SENSOR_RDY within 12 ms, COEF_RDY within 40 ms */
    int r = dps_waitBits(DPS368_MEAS_SENSOR_RDY | DPS368_MEAS_COEF_RDY, DPS368_STARTUP_TIMEOUT_MS);

    dps_unlock(lk);
    return r;
}

int DPS368_readCoefficients(void)
{
    uint8_t b[DPS368_COEF_LEN];
    uint8_t src = 0;
    int lk = dps_lock();
    if (lk < 0) return -1;

    int ok = dps_waitBits(DPS368_MEAS_COEF_RDY, DPS368_STARTUP_TIMEOUT_MS) == 0 &&
             dps_rd(DPS368_COEF_REG, b, DPS368_COEF_LEN) == 0 &&
             dps_rd(DPS368_COEF_SRCE_REG, &src, 1) == 0;

    if (ok) {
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
        dps.tmp_ext = (src & 0x80) ? DPS368_TMP_EXT : 0;
        dps.coef_valid = 1;
    }

    dps_unlock(lk);
    return ok ? 0 : -1;
}

int DPS368_measConfig(void)
{
    uint8_t prs = DPS368_CFG(DPS368_P_RATE, DPS368_P_PRC);
    uint8_t tmp = (uint8_t)(DPS368_CFG(DPS368_T_RATE, DPS368_T_PRC) | dps.tmp_ext);
    uint8_t cfg = 0;
    int lk = dps_lock();
    if (lk < 0) return -1;

    int r = -1;
    if (dps_wr(DPS368_PRS_CFG_REG, prs) == 0 &&
        dps_wr(DPS368_TMP_CFG_REG, tmp) == 0 &&
        dps_rd(DPS368_CFG_REG, &cfg, 1) == 0)
    {
        /* Result shift must be set when oversampling > 8x (sec 8.6); FIFO off */
        cfg &= (uint8_t)~(DPS368_CFG_P_SHIFT | DPS368_CFG_T_SHIFT | DPS368_CFG_FIFO_EN);
        if (DPS368_P_PRC > DPS368_PRC_8X) cfg |= DPS368_CFG_P_SHIFT;
        if (DPS368_T_PRC > DPS368_PRC_8X) cfg |= DPS368_CFG_T_SHIFT;
        if (dps_wr(DPS368_CFG_REG, cfg) == 0) {
            dps_updateScale(prs, tmp);
            r = 0;
        }
    }

    dps_unlock(lk);
    return r;
}

/* Internal readers (caller holds the lock): 0 = ok, -1 = failed.
 * Separate from the public float functions because -1.0 is also a valid temperature. */
static int dps_readTemp(float *out)
{
    uint8_t b[3];
    if (dps_pollFlag(DPS368_MEAS_TMP_RDY) != 0) return -1;
    if (dps_rd(DPS368_TMP_B2_REG, b, 3) != 0)    return -1;

    /* Tcomp in deg C (sec 4.9.2) */
    *out = dps_compTemp(dps_sext(dps_be24(b), 24));
    return 0;
}

static int dps_readPressure(float *out)
{
    uint8_t b[3];
    if (dps_pollFlag(DPS368_MEAS_PRS_RDY) != 0) return -1;
    if (dps_rd(DPS368_PRS_B2_REG, b, 3) != 0)    return -1;

    /* Need a temperature for compensation; if none cached, use the temp result register */
    if (!dps.have_tsc) {
        uint8_t t[3];
        if (dps_rd(DPS368_TMP_B2_REG, t, 3) != 0) return -1;
        (void)dps_compTemp(dps_sext(dps_be24(t), 24));
    }

    /* Pcomp in Pa (sec 4.9.1) */
    *out = dps_compPressure(dps_sext(dps_be24(b), 24), dps.last_tsc);
    return 0;
}

float DPS368_readTemp_poll(void)
{
    float t;
    int lk = dps_lock();
    if (lk < 0) return -1.0f;
    int r = dps_readTemp(&t);
    dps_unlock(lk);
    return (r == 0) ? t : -1.0f;
}

float DPS368_readPressure_poll(void)
{
    float p;
    int lk = dps_lock();
    if (lk < 0) return -1.0f;
    int r = dps_readPressure(&p);
    dps_unlock(lk);
    return (r == 0) ? p : -1.0f;
}

/* Product and revision ID (sec 8.10): 1 = match, -1 = wrong ID, 0 = read 0 / bus error */
int DPS368_checkChipID(void)
{
    uint8_t id = DPS368_read8(DPS368_ID_REG);

    if (id == DPS368_PRODUCT_ID)
        return 1;
    else if (id != 0)
        return -1;
    return 0;
}

/* Command mode (sec 4.1): one measurement, then the sensor returns to standby.
 * For a full reading: startOneShot(CMD_TMP); readTemp_poll();
 *                     startOneShot(CMD_PRS); readPressure_poll();          */
int DPS368_startOneShot(uint8_t mode)
{
    if (mode != DPS368_MODE_CMD_PRS && mode != DPS368_MODE_CMD_TMP)
        return -1;

    int lk = dps_lock();
    if (lk < 0) return -1;

    /* Leave background mode first (command mode is entered from standby) */
    int r = (dps_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_STANDBY) == 0 &&
             dps_wr(DPS368_MEAS_CFG_REG, mode) == 0) ? 0 : -1;

    dps_unlock(lk);
    return r;
}

/* Bring the sensor back to a known-good state: reset the I2C peripheral (clears a
 * stuck HAL state / lock), then soft-reset and fully re-initialise the DPS368. */
int DPS368_recover(void)
{
    static uint32_t last_try;
    static uint8_t  tried;
    uint32_t now = HAL_GetTick();

    if (tried && (now - last_try) < DPS368_RECOVER_MIN_INTERVAL_MS)
        return -1;                      // don't hammer a sensor that's really gone
    tried = 1;
    last_try = now;

    int lk = dps_lock();
    if (lk < 0) return -1;

    int r = -1;
    (void)HAL_I2C_DeInit(&DPS368_I2C);
    if (HAL_I2C_Init(&DPS368_I2C) == HAL_OK)
        r = DPS368_init();

    dps_unlock(lk);
    return r;
}

int DPS368_readAll(BaroData_t *out)
{
    static uint8_t fails;
    float temp = -1.0f, pressure = -1.0f;
    int ok = 0;

    int lk = dps_lock();
    if (lk >= 0) {
        // Health check (one 2-byte read of MEAS_CFG + CFG_REG): the sensor must be in
        // continuous P+T mode with the FIFO off. If not, fix it now.
        uint8_t s[2];
        if (dps_rd(DPS368_MEAS_CFG_REG, s, 2) == 0 &&
            ((s[0] & DPS368_MEAS_CTRL_MASK) != DPS368_MODE_BG_ALL || (s[1] & DPS368_CFG_FIFO_EN)))
        {
            (void)DPS368_recover();
        }

        // Temperature first so the pressure uses the newest one
        ok = (dps_readTemp(&temp) == 0) && (dps_readPressure(&pressure) == 0);

        // A reading far outside the sensor's range also means something is wrong
        ok = ok && temp >= DPS368_T_MIN_C && temp <= DPS368_T_MAX_C
                && pressure >= DPS368_P_MIN_PA && pressure <= DPS368_P_MAX_PA;

        // Covers: sensor stopped measuring, I2C errors, HAL handle stuck busy, garbage data
        if (ok)
            fails = 0;
        else if (++fails >= DPS368_MAX_FAILS && DPS368_recover() == 0)
            fails = 0;

        dps_unlock(lk);
    }

    if (out) {
        out->temp = temp;
        out->pressure = pressure;
        out->tick = HAL_GetTick();
    }
    return ok ? 0 : -1;
}

// --------------- TESTING ---------------

static struct {
    uint8_t  have_t;
    float    tsc;
    uint32_t start_tick;
    uint32_t entry_idx;   /* FIFO entries (P+T) read since start */
    dps368_loss_stats_t st;
} lt;

/* Log an out-of-range entry. Returns 1 if it should count as a failure. */
static int lt_bad(uint32_t idx, uint32_t raw, uint8_t is_temp, int32_t value)
{
    if (lt.st.bad_first_idx == 0xFFFFFFFFu) {
        lt.st.bad_first_idx     = idx;
        lt.st.bad_first_raw     = raw;
        lt.st.bad_first_is_temp = is_temp;
        lt.st.bad_first_value   = value;
    }
    lt.st.bad_last_idx = idx;

    if (idx < DPS368_TEST_SETTLE_ENTRIES) {
        lt.st.settle_bad++;
        return 0;
    }
    return 1;
}

static void lt_dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->LAR = 0xC5ACCE55;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

static int lt_begin(void)
{
    uint8_t cfg = 0;

    memset(&lt, 0, sizeof(lt));
    lt.st.bad_first_idx = 0xFFFFFFFFu;

    if (!dps.coef_valid && DPS368_readCoefficients() != 0) return -1;

    // Stop, then empty the FIFO
    if (dps_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_STANDBY)) return -1;
    dps_delay(5);
    if (dps_wr(DPS368_RESET_REG, DPS368_RESET_FIFO_FLUSH)) return -1;

    // Fastest rate: P and T both 128 Hz, single oversampling (no shift needed).
    //   128 * 3.6 ms * 2 = 922 ms < 1 s (sec 4.4)
    uint8_t prs = DPS368_CFG(DPS368_RATE_128HZ, DPS368_PRC_1X);
    uint8_t tmp = (uint8_t)(DPS368_CFG(DPS368_RATE_128HZ, DPS368_PRC_1X) | dps.tmp_ext);
    if (dps_wr(DPS368_PRS_CFG_REG, prs)) return -1;
    if (dps_wr(DPS368_TMP_CFG_REG, tmp)) return -1;
    dps_updateScale(prs, tmp);

    if (dps_rd(DPS368_CFG_REG, &cfg, 1)) return -1;
    cfg &= (uint8_t)~(DPS368_CFG_P_SHIFT | DPS368_CFG_T_SHIFT);
    cfg |= DPS368_CFG_FIFO_EN;
    if (dps_wr(DPS368_CFG_REG, cfg)) return -1;

    // Background, continuous P + T
    if (dps_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_BG_ALL)) return -1;

    lt.start_tick = HAL_GetTick();
    return 0;
}

static void lt_service(void)
{
    uint32_t t0 = DWT->CYCCNT;
    uint8_t fs;

    if (dps_rd(DPS368_FIFO_STS_REG, &fs, 1)) {
        lt.st.bus_errors++;
        return;
    }

    // Full = the sensor has stopped recording; anything measured from now until
    // this drain frees space is lost (sec 4.8)
    if (fs & DPS368_FIFO_FULL) {
        lt.st.overflow_events++;
    }

    uint32_t n = 0;
    // No fill count: each 3-byte read of PRS_B2..B0 pops one entry. Only read
    // while FIFO_STS says "not empty": reading at the empty edge races with the
    // sensor writing a new entry and returns a mix of 0x800000 and the new data.
    for (uint32_t i = 0; i < DPS368_FIFO_DEPTH && !(fs & DPS368_FIFO_EMPTY); i++) {
        uint8_t b[3];
        if (dps_rd(DPS368_PRS_B2_REG, b, 3)) {
            lt.st.bus_errors++;
            break;
        }
        uint32_t raw = dps_be24(b);
        if (raw == DPS368_FIFO_EMPTY_WORD) {
            lt.st.empty_reads++;                   // status said data, got none
            break;
        }

        if (dps_rd(DPS368_FIFO_STS_REG, &fs, 1)) { // status for the next entry
            lt.st.bus_errors++;
            fs = DPS368_FIFO_EMPTY;                // stop after this entry
        }

        // MSB 0x80 is never a real reading (it would be about -8.4 million counts);
        // it means a torn read. Drop it rather than let it poison the cached temperature.
        if ((raw & 0xFF0000u) == 0x800000u) {
            lt.st.corrupt_reads++;
            continue;
        }

        n++;
        uint32_t idx = lt.entry_idx++;
        int32_t v = dps_sext(raw, 24);

        if (raw & 1u) {
            // pressure
            lt.st.received++;
            if (!lt.have_t) continue;              // no temperature yet to compensate with
            float p = dps_compPressure(v, lt.tsc);
            if (p < DPS368_P_MIN_PA || p > DPS368_P_MAX_PA) {
                if (lt_bad(idx, raw, 0, (int32_t)p)) lt.st.out_of_range++;
            } else {
                lt.st.last_pressure_pa = (uint32_t)(p + 0.5f);
            }
        } else {
            // temperature
            lt.st.temp_reads++;
            float t = dps_compTemp(v);
            int32_t tc = (int32_t)(t * 100.0f + (t >= 0 ? 0.5f : -0.5f));
            if (t < DPS368_T_MIN_C || t > DPS368_T_MAX_C) {
                if (lt_bad(idx, raw, 1, tc)) lt.st.temp_out_of_range++;
            } else {
                lt.st.last_temp_centi_c = tc;
                lt.tsc = dps.last_tsc;             // only compensate with good temperatures
                lt.have_t = 1;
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

    // Put the sensor back into normal operation from scratch (soft reset turns the
    // FIFO off and restores defaults) rather than restoring saved registers.
    (void)dps_wr(DPS368_MEAS_CFG_REG, DPS368_MODE_STANDBY);
    (void)dps_wr(DPS368_RESET_REG, DPS368_RESET_FIFO_FLUSH);
    if (DPS368_init() == 0)
        return 0;

    // One retry with the I2C peripheral reset as well
    (void)HAL_I2C_DeInit(&DPS368_I2C);
    if (HAL_I2C_Init(&DPS368_I2C) != HAL_OK)
        return -1;
    return DPS368_init();
}

int DPS368_LossTest_Run(uint32_t duration_ms, uint32_t service_period_us,
                        dps368_loss_stats_t *out)
{
    // Hold the bus for the whole test: BaroTask / PeripheralCheck wait until it's done
    // instead of reading (and popping) FIFO entries or reconfiguring the sensor mid-test.
    int lk = dps_lock();
    if (lk < 0) return -1;

    int r;
    lt_dwt_init();
    if (lt_begin() != 0) {
        (void)lt_end(NULL);
        r = -1;
    } else {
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
        r = lt_end(out);
    }

    dps_unlock(lk);
    return r;
}
