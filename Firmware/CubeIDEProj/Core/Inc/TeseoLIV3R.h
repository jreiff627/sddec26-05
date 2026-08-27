#ifndef TESEO_LIV3R_H
#define TESEO_LIV3R_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "stm32h7xx_hal.h"
#include "main.h"

extern UART_HandleTypeDef huart2;
// ---------------------------------------------------------------------------
// Buffer sizes
// ---------------------------------------------------------------------------
#define GPS_LINE_BUFFER_SIZE  128   // Single NMEA sentence, including \r\n + null

// ---------------------------------------------------------------------------
// NMEA sentence identifiers
// ---------------------------------------------------------------------------
#define NMEA_GGA  "$GNGGA"
#define NMEA_RMC  "$GNRMC"
#define NMEA_VTG  "$GNVTG"
#define NMEA_GSA  "$GNGSA"

// ---------------------------------------------------------------------------
// Fix quality values (GGA field 6)
// ---------------------------------------------------------------------------
#define GPS_FIX_NONE        0
#define GPS_FIX_GPS         1
#define GPS_FIX_DGPS        2
#define GPS_FIX_PPS         3
#define GPS_FIX_RTK         4
#define GPS_FIX_FLOAT_RTK   5

// ---------------------------------------------------------------------------
// Parsed GPS data structure
// ---------------------------------------------------------------------------
typedef struct {
    float    latitude;
    float    longitude;
    float    altitude;

    float    speed_knots;
    float    speed_mps;
    float    course;

    uint8_t  fix_quality;
    uint8_t  satellites;
    float    hdop;

    uint8_t  hours;
    uint8_t  minutes;
    uint8_t  seconds;

    uint8_t  data_ready;
    uint8_t  valid;
} GPS_Data_t;

extern GPS_Data_t gps_data;

// ---------------------------------------------------------------------------
// Init / configuration
// ---------------------------------------------------------------------------
int  GPS_Init(void);
int  GPS_SetBaudRate(uint32_t baud);
int  GPS_SetUpdateRate(uint8_t rate_hz);

// ---------------------------------------------------------------------------
// Polling driver — call GPS_Poll() as often as possible from the main loop.
// It is non-blocking: it only consumes a byte if one is already sitting in
// the UART's RX register, otherwise it returns immediately.
// ---------------------------------------------------------------------------
void GPS_Poll(void);

// ---------------------------------------------------------------------------
// Data processing / access
// ---------------------------------------------------------------------------
void GPS_Process(void);              // Call in main loop; parses pending sentence
int  GPS_GetData(GPS_Data_t *out);   // Copy latest fix; returns 0 if valid new data

// ---------------------------------------------------------------------------
// Internal NMEA parsing helpers (exposed for unit-test convenience)
// ---------------------------------------------------------------------------
void GPS_ParseLine(char *sentence);
int  GPS_ParseGGA(char *sentence, GPS_Data_t *data);
int  GPS_ParseRMC(char *sentence, GPS_Data_t *data);
int  GPS_VerifyChecksum(const char *sentence);
float GPS_NMEAToDecimal(const char *str, char hemisphere);

// ---------------------------------------------------------------------------
// Proprietary command transmit helper
// ---------------------------------------------------------------------------
int  GPS_SendCommand(const char *cmd);

#endif // TESEO_LIV3R_H
