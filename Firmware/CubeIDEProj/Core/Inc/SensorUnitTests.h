#ifndef SENSOR_UNIT_TESTS_H
#define SENSOR_UNIT_TESTS_H

#include "cJSON.h"


//  Runs every sensor unit test and returns one JSON object:
//
//    {
//      "Test1": { "time": 1000, "Sensor": "IMU", "Name": "...", "passed": "passed", "Details": {...} },
//      "Test2": { "time": 1000, "Sensor": "BAR", "Name": "...", "passed": "failed",
//                 "Reason": "FIFO overflow (samples lost)", "Details": {...} }
//    }

cJSON *SensorUnitTests_RunAll(const char *name);

#endif
