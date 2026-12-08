#include "SensorUnitTests.h"
#include "ICM40609.h"
#include "DPS368.h"
#include "MMC5983MA.h"
#include <stdio.h>
#include <string.h>


// Common part of every test result
static cJSON *make_result(const char *sensor, const char *name, uint32_t duration_ms, const char *fail)
{
    cJSON *t = cJSON_CreateObject();
    cJSON_AddNumberToObject(t, "time",   duration_ms);
    cJSON_AddStringToObject(t, "Sensor", sensor);
    cJSON_AddStringToObject(t, "Name",   name);
    cJSON_AddStringToObject(t, "passed", fail ? "failed" : "passed");
    if (fail)
    {
        cJSON_AddStringToObject(t, "Reason", fail);
    }
    return t;
}

// IMU - ICM40609
static cJSON *test_imu(const char *name)
{
    imu_loss_stats_t st;
    const char *fail = NULL;
    memset(&st, 0, sizeof(st));

    if (IMU_LossTest_Run(1000, 1000, 1000, &st) != 0)
        fail = "test could not run (SPI error)";
    else if (st.packets_ok == 0)
    {
    	fail = "no data received";
    }
    else if (st.reads_failed)
    {
    	fail = "SPI bus errors";
    }
    else if (st.bad_headers)
    {
    	fail = "corrupt FIFO packets";
    }
    else if (st.overflow_events)
    {
    	fail = "FIFO overflow";
    }
    else if (st.samples_lost || st.hw_lost_pkts)
    {
    	fail = "samples lost";
    }
    else if (st.invalid_samples)
    {
    	fail = "invalid samples";
    }
    else if (st.ts_anomalies)
    {
    	fail = "timestamp anomalies";
    }

    cJSON *t = make_result("IMU", name, st.duration_ms, fail);

    cJSON *d = cJSON_CreateObject();
    cJSON_AddNumberToObject(d, "Received",        st.packets_ok);
    cJSON_AddNumberToObject(d, "LostTimestamp",   st.samples_lost);
    cJSON_AddNumberToObject(d, "LostChipCounter", st.hw_lost_pkts);
    cJSON_AddNumberToObject(d, "FIFOOverflows",   st.overflow_events);
    cJSON_AddNumberToObject(d, "BusErrors",       st.reads_failed);
    cJSON_AddNumberToObject(d, "BadHeaders",      st.bad_headers);
    cJSON_AddNumberToObject(d, "PeakFIFOBytes",   st.peak_fifo_bytes);
    cJSON_AddItemToObject(t, "Details", d);
    return t;
}

// Barometer - ENS220
//static cJSON *test_baro(const char *name)
//{
//    ens220_loss_stats_t st;
//    const char *fail = NULL;
//    memset(&st, 0, sizeof(st));
//
//    if (ENS220_LossTest_Run(1000, 5000, &st) != 0)
//    {
//        fail = "test could not run (I2C error)";
//    }
//    else if (st.received == 0)
//    {
//    	fail = "no data received";
//    }
//    else if (st.bus_errors)
//    {
//    	fail = "I2C bus errors";
//    }
//    else if (st.partid_fail)
//    {
//    	fail = "part ID check failed";
//    }
//    else if (st.overflow_events)
//    {
//    	fail = "FIFO overflow (samples lost)";
//    }
//    else if (st.empty_reads)
//    {
//    	fail = "empty FIFO reads";
//    }
//    else if (st.out_of_range || st.temp_out_of_range)
//    {
//    	fail = "reading out of range";
//    }
//    else if (st.rate_hz < ENS220_TEST_NOMINAL_HZ * 3u / 4u || st.rate_hz > ENS220_TEST_NOMINAL_HZ * 5u / 4u)
//    {
//        fail = "sample rate off nominal";
//    }
//
//    cJSON *t = make_result("BAR", name, st.duration_ms, fail);
//
//    cJSON *d = cJSON_CreateObject();
//    cJSON_AddNumberToObject(d, "Received",      st.received);
//    cJSON_AddNumberToObject(d, "RateHz",        st.rate_hz);
//    cJSON_AddNumberToObject(d, "FIFOOverflows", st.overflow_events);
//    cJSON_AddNumberToObject(d, "FIFOFullSeen",  st.fifo_full_seen);
//    cJSON_AddNumberToObject(d, "PeakFIFOFill",  st.peak_fill);
//    cJSON_AddNumberToObject(d, "BusErrors",     st.bus_errors);
//    cJSON_AddNumberToObject(d, "EmptyReads",    st.empty_reads);
//    cJSON_AddNumberToObject(d, "OutOfRange",    st.out_of_range + st.temp_out_of_range);
//    cJSON_AddNumberToObject(d, "TempReads",     st.temp_reads);
//    cJSON_AddNumberToObject(d, "PressurePa",    st.last_pressure_pa);
//    cJSON_AddNumberToObject(d, "TempC",         st.last_temp_centi_c / 100.0);
//    cJSON_AddItemToObject(t, "Details", d);
//    return t;
//}


// Barometer - DPS368
static cJSON *test_baro(const char *name)
{
    dps368_loss_stats_t st;
    const char *fail = NULL;
    memset(&st, 0, sizeof(st));

    if (DPS368_LossTest_Run(1000, 5000, &st) != 0)
    {
        fail = "test could not run (I2C error)";
    }
    else if (st.received == 0)
    {
    	fail = "no data received";
    }
    else if (st.bus_errors)
    {
    	fail = "I2C bus errors";
    }
    else if (st.partid_fail)
    {
    	fail = "part ID check failed";
    }
    else if (st.overflow_events)
    {
    	// DPS368 stops recording when the FIFO is full, so "full" already means lost samples
    	fail = "FIFO full (samples lost)";
    }
    else if (st.empty_reads)
    {
    	fail = "empty FIFO reads";
    }
    else if (st.corrupt_reads)
    {
    	fail = "corrupt FIFO reads";
    }
    else if (st.temp_reads == 0)
    {
    	fail = "no temperature data";      // pressure can't be compensated without it
    }
    else if (st.out_of_range || st.temp_out_of_range)
    {
    	fail = "reading out of range";
    }
    else if (st.rate_hz < DPS368_TEST_NOMINAL_HZ * 3u / 4u || st.rate_hz > DPS368_TEST_NOMINAL_HZ * 5u / 4u)
    {
        fail = "sample rate off nominal";
    }

    cJSON *t = make_result("BAR", name, st.duration_ms, fail);

    cJSON *d = cJSON_CreateObject();
    cJSON_AddNumberToObject(d, "Received",      st.received);
    cJSON_AddNumberToObject(d, "Expected",      st.expected);
    cJSON_AddNumberToObject(d, "RateHz",        st.rate_hz);
    cJSON_AddNumberToObject(d, "FIFOOverflows", st.overflow_events);
    cJSON_AddNumberToObject(d, "PeakFIFOFill",  st.peak_fill);
    cJSON_AddNumberToObject(d, "MaxServiceUs",  st.max_service_us);
    cJSON_AddNumberToObject(d, "PartIDFails",   st.partid_fail);
    cJSON_AddNumberToObject(d, "BusErrors",     st.bus_errors);
    cJSON_AddNumberToObject(d, "EmptyReads",    st.empty_reads);
    cJSON_AddNumberToObject(d, "CorruptReads",  st.corrupt_reads);
    cJSON_AddNumberToObject(d, "POutOfRange",   st.out_of_range);
    cJSON_AddNumberToObject(d, "TOutOfRange",   st.temp_out_of_range);
    cJSON_AddNumberToObject(d, "SettleBad",     st.settle_bad);
    cJSON_AddNumberToObject(d, "TempReads",     st.temp_reads);
    cJSON_AddNumberToObject(d, "PressurePa",    st.last_pressure_pa);
    cJSON_AddNumberToObject(d, "TempC",         st.last_temp_centi_c / 100.0);
    if (st.bad_first_idx != 0xFFFFFFFFu)
    {
        char raw[9];
        snprintf(raw, sizeof(raw), "%06lX", (unsigned long)st.bad_first_raw);
        cJSON_AddNumberToObject(d, "BadFirstIdx",  st.bad_first_idx);
        cJSON_AddNumberToObject(d, "BadLastIdx",   st.bad_last_idx);
        cJSON_AddStringToObject(d, "BadFirstType", st.bad_first_is_temp ? "T" : "P");
        cJSON_AddStringToObject(d, "BadFirstRaw",  raw);
        cJSON_AddNumberToObject(d, "BadFirstVal",  st.bad_first_is_temp ? st.bad_first_value / 100.0
                                                                       : (double)st.bad_first_value);
    }
    cJSON_AddItemToObject(t, "Details", d);
    return t;
}


// Magnetometer - MMC5983MA

#define MAG_MIN_FIELD_MG   50u   // Earth's field is ~250-650 mG

static cJSON *test_mag(const char *name)
{
    mmc_loss_stats_t st;
    const char *fail = NULL;
    memset(&st, 0, sizeof(st));

    if (MMC5983MA_LossTest_Run(1000, &st) != 0)
        fail = "test could not run (I2C error)";
    else if (st.received == 0)                              fail = "no data received";
    else if (st.bus_errors)                                 fail = "I2C bus errors";
    else if (st.partid_fail)                                fail = "part ID check failed";
    else if (st.timeouts)                                   fail = "measurements lost (timeout)";
    else if (st.saturated)                                  fail = "reading saturated";
    else if (st.max_identical_run >= MMC_FROZEN_RUN)        fail = "data frozen";
    else if (!st.setreset_ran || st.field_mG < MAG_MIN_FIELD_MG)
                                                            fail = "SET/RESET check failed";
    else if (!st.temp_ran || st.temp_deci_c < -400 || st.temp_deci_c > 1050)
                                                            fail = "temperature out of range";

    cJSON *t = make_result("MAG", name, st.duration_ms, fail);

    cJSON *d = cJSON_CreateObject();
    cJSON_AddNumberToObject(d, "Triggered",       st.triggered);
    cJSON_AddNumberToObject(d, "Received",        st.received);
    cJSON_AddNumberToObject(d, "RateHz",          st.rate_hz);
    cJSON_AddNumberToObject(d, "Timeouts",        st.timeouts);
    cJSON_AddNumberToObject(d, "BusErrors",       st.bus_errors);
    cJSON_AddNumberToObject(d, "Saturated",       st.saturated);
    cJSON_AddNumberToObject(d, "MaxIdenticalRun", st.max_identical_run);
    cJSON_AddNumberToObject(d, "MaxMeasUs",       st.max_meas_us);
    cJSON_AddNumberToObject(d, "FieldmG",         st.field_mG);
    cJSON_AddNumberToObject(d, "XmG",             st.last_mG[0]);
    cJSON_AddNumberToObject(d, "YmG",             st.last_mG[1]);
    cJSON_AddNumberToObject(d, "ZmG",             st.last_mG[2]);
    cJSON_AddNumberToObject(d, "TempC",           st.temp_deci_c / 10.0);
    cJSON_AddItemToObject(t, "Details", d);
    return t;
}

// Test list
typedef struct {
    const char *sensor;
    cJSON *(*run)(const char *name);
} unit_test_t;

static const unit_test_t s_tests[] = {
    { "IMU", test_imu  },
    { "BAR", test_baro },
    { "MAG", test_mag  },
};

cJSON *SensorUnitTests_RunAll(const char *name)
{
    cJSON *root = cJSON_CreateObject();
    char key[16];

    for (unsigned i = 0; i < sizeof(s_tests) / sizeof(s_tests[0]); i++)
    {
        snprintf(key, sizeof(key), "Test%u", i + 1u);

        cJSON *result;
//        if (dshot_get_armed())
//            result = make_result(s_tests[i].sensor, name, 0, "refused: motors armed");
//        else
            result = s_tests[i].run(name);

        cJSON_AddItemToObject(root, key, result);
    }
    return root;
}
