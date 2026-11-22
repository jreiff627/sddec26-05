#ifndef TESEO_LIV3R_H
#define TESEO_LIV3R_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "stm32h7xx_hal.h"
#include "main.h"

extern UART_HandleTypeDef huart3;
extern volatile uint32_t gps_rx_count;    // bytes received on USART3

// ---------------------------------------------------------------------------
// Buffer sizes
// ---------------------------------------------------------------------------
#define GPS_LINE_BUFFER_SIZE  128   // Single NMEA sentence, including \r\n + null
#define GPS_MAX_FIELDS        24    // Max comma-separated fields in one sentence
#define GPS_MAX_SATS          24    // Satellites kept in the in-view table (all systems)

// ---------------------------------------------------------------------------
// Debug capture: records raw UART bytes starting GPS_CAP_DELAY_MS after boot.
// Set GPS_DEBUG_CAPTURE to 0 to remove it from the build.
// ---------------------------------------------------------------------------
#define GPS_DEBUG_CAPTURE     1
#define GPS_CAP_SIZE          2048
#define GPS_CAP_DELAY_MS      120000

#if GPS_DEBUG_CAPTURE
extern volatile uint8_t  gps_cap[GPS_CAP_SIZE];
extern volatile uint16_t gps_cap_idx;
#endif
extern volatile uint32_t gps_err_count;   // UART overrun/noise/framing errors

// Test log (see GPS_LOG_ENABLE in TeseoLIV3R.c): NMEA text kept in RAM,
// exported from CubeIDE as a .txt file for gnss_plots.py
extern char              gps_log[];
extern volatile uint32_t gps_log_len;     // bytes written so far
extern volatile uint8_t  gps_log_full;    // 1 when the buffer is full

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
// Fix mode values (GSA field 2)
// ---------------------------------------------------------------------------
#define GPS_MODE_NO_FIX     1
#define GPS_MODE_2D         2
#define GPS_MODE_3D         3

// ---------------------------------------------------------------------------
// One satellite from a GSV sentence
// ---------------------------------------------------------------------------
typedef struct {
    char     system;      // 'P' = GPS ($GPGSV), 'L' = GLONASS ($GLGSV), etc.
    uint8_t  prn;         // Satellite ID
    uint8_t  elevation;   // Degrees above horizon (0 = unknown before almanac)
    uint16_t azimuth;     // Degrees from north
    uint8_t  snr;         // C/N0 in dB-Hz, 0 = not tracked
} GPS_SatInfo_t;

// ---------------------------------------------------------------------------
// Parsed GPS data structure
// ---------------------------------------------------------------------------
typedef struct {
    // Position (valid only when fix_quality > 0)
    float    latitude;
    float    longitude;
    float    altitude;        // Metres above mean sea level

    // Motion (from RMC, valid only when status is 'A')
    float    speed_knots;
    float    speed_mps;
    float    course;          // Degrees true

    // Fix status
    uint8_t  fix_quality;     // GGA: 0 none, 1 GPS, 2 DGPS ...
    uint8_t  fix_mode;        // GSA: 1 none, 2 = 2D, 3 = 3D
    uint8_t  satellites;      // GGA: satellites used in the solution
    float    hdop;
    float    pdop;
    float    vdop;

    // UTC time and date. Before the module has decoded time from a satellite
    // it reports time since power-up and a default date (07/12/2014), so check
    // time_valid before trusting these.
    uint8_t  hours;
    uint8_t  minutes;
    uint8_t  seconds;
    uint16_t milliseconds;
    uint8_t  day;
    uint8_t  month;
    uint16_t year;
    uint8_t  time_valid;

    // Satellites in view (from GSV)
    uint8_t  sats_in_view;    // GPS ($GPGSV)
    uint8_t  glo_in_view;     // GLONASS ($GLGSV)
    uint8_t  snr_max;         // Strongest C/N0 currently seen, dB-Hz
    uint8_t  sat_count;       // Entries used in sats[]
    GPS_SatInfo_t sats[GPS_MAX_SATS];

    uint8_t  data_ready;
    uint8_t  valid;
} GPS_Data_t;

extern GPS_Data_t gps_data;

// ---------------------------------------------------------------------------
// Init / configuration
// ---------------------------------------------------------------------------
int  GPS_Init(void);
int  GPS_SoftReset(void);
int  GPS_SetBaudRate(uint32_t baud);
int  GPS_SetUpdateRate(uint8_t rate_hz);

// ---------------------------------------------------------------------------
// Polling driver: call GPS_Poll() as often as possible from the main loop.
// Non-blocking: consumes a byte only if one is waiting in the UART.
// ---------------------------------------------------------------------------
void GPS_Poll(void);

// ---------------------------------------------------------------------------
// Data processing / access
// ---------------------------------------------------------------------------
void GPS_Process(void);              // Call in main loop; parses pending sentence
int  GPS_GetData(GPS_Data_t *out);   // Copy latest fix; returns 0 if valid new data

// ---------------------------------------------------------------------------
// NMEA parsing helpers (exposed for unit-test convenience)
// ---------------------------------------------------------------------------
void  GPS_ParseLine(char *sentence);
int   GPS_ParseGGA(char *sentence, GPS_Data_t *data);
int   GPS_ParseRMC(char *sentence, GPS_Data_t *data);
int   GPS_ParseGSA(char *sentence, GPS_Data_t *data);
int   GPS_ParseGSV(char *sentence, GPS_Data_t *data);
int   GPS_VerifyChecksum(const char *sentence);
float GPS_NMEAToDecimal(const char *str, char hemisphere);

// ---------------------------------------------------------------------------
// Command transmit
// ---------------------------------------------------------------------------
int  GPS_SendCommand(const char *cmd);   // Full sentence incl. $, *XX and \r\n
int  GPS_SendNMEA(const char *body);     // Body only; adds $, checksum, \r\n

// ---------------------------------------------------------------------------
// Debug
// ---------------------------------------------------------------------------
void GPS_DebugDump(void);

#endif // TESEO_LIV3R_H
