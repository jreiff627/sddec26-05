/*
 * DPS368.h
 *
 *  Infineon DPS368 barometric pressure / temperature sensor (board revB).
 *  Replaces ENS220.h. Register map and behaviour from the DPS368 datasheet v1.1.
 */

#ifndef INC_DPS368_H_
#define INC_DPS368_H_

#include <stdint.h>
#include "stm32h7xx_hal.h"
extern I2C_HandleTypeDef hi2c2;

/* ---------------- Bus ---------------- */
#define DPS368_I2C                hi2c2
#define DPS368_I2C_TIMEOUT_MS     10u
/* 7-bit address (sec 6.1): 0x77 if SDO is floating / pulled up to VDDIO,
 * 0x76 if SDO is pulled down to GND. Check the revB schematic. */
#define DPS368_I2C_ADDR           0x77u

/* ---------------- Registers (sec 7/8) ---------------- */
#define DPS368_PRS_B2_REG         0x00   /* pressure MSB  (24-bit 2's complement, MSB first) */
#define DPS368_PRS_B1_REG         0x01
#define DPS368_PRS_B0_REG         0x02
#define DPS368_TMP_B2_REG         0x03   /* temperature MSB */
#define DPS368_TMP_B1_REG         0x04
#define DPS368_TMP_B0_REG         0x05
#define DPS368_PRS_CFG_REG        0x06
#define DPS368_TMP_CFG_REG        0x07
#define DPS368_MEAS_CFG_REG       0x08
#define DPS368_CFG_REG            0x09
#define DPS368_INT_STS_REG        0x0A
#define DPS368_FIFO_STS_REG       0x0B
#define DPS368_RESET_REG          0x0C
#define DPS368_ID_REG             0x0D
#define DPS368_COEF_REG           0x10   /* 0x10..0x21, 18 bytes */
#define DPS368_COEF_LEN           18u
#define DPS368_COEF_SRCE_REG      0x28

#define DPS368_PRODUCT_ID         0x10   /* REV_ID=1, PROD_ID=0 (sec 8.10) */

/* PRS_CFG / TMP_CFG fields */
#define DPS368_RATE_1HZ           0x0
#define DPS368_RATE_2HZ           0x1
#define DPS368_RATE_4HZ           0x2
#define DPS368_RATE_8HZ           0x3
#define DPS368_RATE_16HZ          0x4
#define DPS368_RATE_32HZ          0x5
#define DPS368_RATE_64HZ          0x6
#define DPS368_RATE_128HZ         0x7
#define DPS368_PRC_1X             0x0    /* 3.6 ms */
#define DPS368_PRC_2X             0x1    /* 5.2 ms */
#define DPS368_PRC_4X             0x2    /* 8.4 ms */
#define DPS368_PRC_8X             0x3    /* 14.8 ms */
#define DPS368_PRC_16X            0x4    /* 27.6 ms, needs result shift */
#define DPS368_PRC_32X            0x5
#define DPS368_PRC_64X            0x6
#define DPS368_PRC_128X           0x7
#define DPS368_CFG(rate, prc)     ((uint8_t)(((rate) << 4) | (prc)))
#define DPS368_TMP_EXT            0x80   /* use MEMS temperature sensor */

/* Normal-operation settings used by DPS368_measConfig().
 * Constraint (sec 4.4): P_rate*P_time + T_rate*T_time < 1 s.
 * 16 Hz x 27.6 ms + 16 Hz x 3.6 ms = 499 ms. */
#define DPS368_P_RATE             DPS368_RATE_16HZ
#define DPS368_P_PRC              DPS368_PRC_16X
#define DPS368_T_RATE             DPS368_RATE_16HZ
#define DPS368_T_PRC              DPS368_PRC_1X

/* MEAS_CFG (sec 8.5) */
#define DPS368_MEAS_COEF_RDY      0x80
#define DPS368_MEAS_SENSOR_RDY    0x40
#define DPS368_MEAS_TMP_RDY       0x20
#define DPS368_MEAS_PRS_RDY       0x10
#define DPS368_MEAS_CTRL_MASK     0x07
#define DPS368_MODE_STANDBY       0x00
#define DPS368_MODE_CMD_PRS       0x01
#define DPS368_MODE_CMD_TMP       0x02
#define DPS368_MODE_BG_PRS        0x05
#define DPS368_MODE_BG_TMP        0x06
#define DPS368_MODE_BG_ALL        0x07

/* CFG_REG (sec 8.6) */
#define DPS368_CFG_INT_HL         0x80
#define DPS368_CFG_INT_FIFO       0x40
#define DPS368_CFG_INT_TMP        0x20
#define DPS368_CFG_INT_PRS        0x10
#define DPS368_CFG_T_SHIFT        0x08
#define DPS368_CFG_P_SHIFT        0x04
#define DPS368_CFG_FIFO_EN        0x02
#define DPS368_CFG_SPI_MODE       0x01

/* FIFO_STS (sec 8.8) */
#define DPS368_FIFO_FULL          0x02
#define DPS368_FIFO_EMPTY         0x01

/* RESET (sec 8.9) */
#define DPS368_RESET_FIFO_FLUSH   0x80
#define DPS368_RESET_SOFT         0x09

/* Timing (sec 3.6) */
#define DPS368_STARTUP_TIMEOUT_MS 100u   /* COEF_RDY max 40 ms after reset */
/* Must be longer than one measurement period at the configured rate:
 * 16 Hz = 62.5 ms, so 250 ms = 4 periods. Raise it if you lower DPS368_P_RATE/T_RATE. */
#define DPS368_POLL_TIMEOUT_MS    250u

/* Bus mutex: max wait for another task's operation to finish. The loss test holds
 * the bus for its whole duration (~1 s + re-init), so keep this comfortably above that. */
#define DPS368_LOCK_TIMEOUT_MS          2000u

/* Self-recovery in DPS368_readAll() */
#define DPS368_MAX_FAILS                3u     /* consecutive bad readAll() calls before recovering */
#define DPS368_RECOVER_MIN_INTERVAL_MS  1000u  /* don't retry recovery more often than this */

/* ---------------- Loss test ---------------- */
#define DPS368_FIFO_DEPTH         32u
#define DPS368_FIFO_EMPTY_WORD    0x800000u   /* value read once the FIFO is drained */
#define DPS368_TEST_NOMINAL_HZ    128u        /* fastest P rate; T also at 128 Hz */
#define DPS368_P_MIN_PA           30000.0f    /* 300 hPa  */
#define DPS368_P_MAX_PA           120000.0f   /* 1200 hPa */
#define DPS368_T_MIN_C            (-40.0f)
#define DPS368_T_MAX_C            85.0f

typedef struct {
    uint32_t duration_ms;
    uint32_t received;           // pressure samples read from the FIFO
    uint32_t expected;           // pressure samples the sensor should have produced (nominal rate)
    uint32_t overflow_events;    // drains that found FIFO_FULL: sensor stopped recording, samples lost
    uint32_t bus_errors;         // HAL I2C error / NACK / timeout / busy
    uint32_t empty_reads;        // FIFO_STS said not empty but the read returned 0x800000
    uint32_t corrupt_reads;      // FIFO word with MSB 0x80 (torn read), discarded
    uint32_t out_of_range;       // pressure outside 300..1200 hPa
    uint32_t temp_reads;         // temperature samples read from the FIFO
    uint32_t temp_out_of_range;  // temperature outside -40..85 C
    uint32_t partid_fail;        // periodic product-ID check failed
    uint32_t peak_fill;          // most entries (P+T) drained in one service (0..32)
    uint32_t rate_hz;            // measured pressure sample rate
    uint32_t max_service_us;     // longest single drain
    uint32_t last_pressure_pa;   // last good reading, Pa
    int32_t  last_temp_centi_c;  // last good reading, 0.01 C

    /* Diagnostics */
    uint32_t settle_bad;         // out-of-range entries in the first DPS368_TEST_SETTLE_ENTRIES (not counted as failures)
    uint32_t bad_first_idx;      // FIFO entry number (0 = first after start) of first out-of-range reading, 0xFFFFFFFF = none
    uint32_t bad_last_idx;       // entry number of the last out-of-range reading
    uint32_t bad_first_raw;      // its raw 24-bit word
    uint8_t  bad_first_is_temp;  // 1 = temperature entry, 0 = pressure
    int32_t  bad_first_value;    // its compensated value: Pa, or 0.01 C
} dps368_loss_stats_t;

/* Entries at the start of the loss test whose range errors are logged but not
 * counted as failures (start-up transient after the mode change). 16 entries = 8 P + 8 T, ~62 ms. */
#define DPS368_TEST_SETTLE_ENTRIES 16u

typedef struct {
    float temp;
    float pressure;
    uint32_t tick;
} BaroData_t;

/* Low level */
int DPS368_ReadBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);   // 1 ok, -1 busy, 0 error
int DPS368_WriteBytes(uint8_t devAddr, uint8_t regAddr, uint8_t *pData, uint16_t size);  // 0 ok, -1 error
void DPS368_write8(uint8_t reg, uint8_t value);
uint8_t DPS368_read8(uint8_t reg);

/* Driver */
int DPS368_init(void);
int DPS368_softReset(void);
int DPS368_readCoefficients(void);
int DPS368_measConfig(void);
float DPS368_readTemp_poll(void);
float DPS368_readPressure_poll(void);
int DPS368_startOneShot(uint8_t mode);   // DPS368_MODE_CMD_TMP or DPS368_MODE_CMD_PRS
int DPS368_checkChipID(void);

int  DPS368_readAll(BaroData_t *out);    // 0 = good reading; out may be NULL. Self-recovers after repeated failures.
int  DPS368_recover(void);               // reset I2C peripheral + full sensor re-init

int DPS368_LossTest_Run(uint32_t duration_ms, uint32_t service_period_us, dps368_loss_stats_t *out);

#endif /* INC_DPS368_H_ */
