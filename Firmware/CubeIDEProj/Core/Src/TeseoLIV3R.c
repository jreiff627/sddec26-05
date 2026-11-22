#include "TeseoLIV3R.h"

// ---------------------------------------------------------------------------
// Module-level globals
// ---------------------------------------------------------------------------

GPS_Data_t gps_data = {0};

// Working line buffer, filled one byte at a time by GPS_Poll()
static char     nmea_line[GPS_LINE_BUFFER_SIZE];
static uint16_t nmea_line_idx   = 0;
static volatile uint8_t nmea_line_ready = 0;
volatile uint32_t gps_rx_count = 0;

// Snapshot of the sentence currently being parsed by GPS_Process()
static char nmea_line_snapshot[GPS_LINE_BUFFER_SIZE];

#if GPS_DEBUG_CAPTURE
volatile uint8_t  gps_cap[GPS_CAP_SIZE];
volatile uint16_t gps_cap_idx = 0;
#endif
volatile uint32_t gps_err_count = 0;

// ---------------------------------------------------------------------------
// Test log: NMEA lines kept in RAM, exported from CubeIDE after the test.
// Keeps every GGA and GSA, and the GSV set every GPS_LOG_GSV_EVERY seconds.
// About 220 bytes/s, so 192 KB holds roughly 14 minutes.
// ---------------------------------------------------------------------------
#define GPS_LOG_ENABLE      1
#define GPS_LOG_SIZE        (192u * 1024u)
#define GPS_LOG_GSV_EVERY   10

#if GPS_LOG_ENABLE
char              gps_log[GPS_LOG_SIZE];
volatile uint32_t gps_log_len  = 0;
volatile uint8_t  gps_log_full = 0;

static void GPS_LogLine(const char *s)
{
    static uint32_t gga_count = 0;
    static uint8_t  keep_gsv  = 1;

    if (gps_log_full || strlen(s) < 6)
        return;

    const char *type = s + 3;
    if (strncmp(type, "GGA", 3) == 0)
    {
        keep_gsv = (gga_count++ % GPS_LOG_GSV_EVERY) == 0;
    }
    else if (strncmp(type, "GSV", 3) == 0)
    {
        if (!keep_gsv)
            return;
    }
    else if (strncmp(type, "GSA", 3) != 0)
    {
        return;                                   // drop RMC, VTG, GLL, PSTM...
    }

    uint32_t n = (uint32_t)strlen(s);
    if (gps_log_len + n + 2 > GPS_LOG_SIZE)
    {
        gps_log_full = 1;                         // stop cleanly when full
        return;
    }
    memcpy(&gps_log[gps_log_len], s, n);
    gps_log_len += n;
    gps_log[gps_log_len++] = '\r';
    gps_log[gps_log_len++] = '\n';
}
#endif

// Internal helpers
static int  GPS_SplitFields(char *buf, char *fields[], int max_fields);
static void GPS_ParseTime(const char *str, GPS_Data_t *data);
static void GPS_ParseDate(const char *str, GPS_Data_t *data);
static void GPS_UpdateSnrMax(GPS_Data_t *data);


//----------------------------------  INIT Functions  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_Init
///
/// Description: Initialises driver state and flushes any stale
/// bytes/error flags in the UART. The module has no reset pin
/// on this board; it boots on power-up and starts sending NMEA
/// at 9600 baud by itself. Call once before the main loop.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success
///
///////////////////////////////////////////////////////////////
int GPS_Init(void)
{
    memset(&gps_data, 0, sizeof(GPS_Data_t));
    nmea_line_idx   = 0;
    nmea_line_ready = 0;

    __HAL_UART_CLEAR_FLAG(&huart3, UART_CLEAR_OREF | UART_CLEAR_NEF | UART_CLEAR_FEF);
    while (huart3.Instance->ISR & USART_ISR_RXNE_RXFNE)
    {
        (void)huart3.Instance->RDR;
    }

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SoftReset
///
/// Description: Sends $PSTMSRR to reboot the GNSS firmware.
/// The module does not reply. Needed after $PSTMSAVEPAR for
/// configuration changes to take effect.
///
///////////////////////////////////////////////////////////////
int GPS_SoftReset(void)
{
    return GPS_SendCommand("$PSTMSRR*49\r\n");
}


//----------------------------------  POLLING RECEIVE  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_Poll
///
/// Description: Non-blocking poll of USART3. If a byte is
/// waiting in RDR it is consumed and appended to the working
/// line buffer. On '\n' the accumulated sentence (with \r\n
/// stripped) is snapshotted and nmea_line_ready is set for
/// GPS_Process() to consume. Clears overrun/noise/framing
/// errors so reception never stalls.
///
/// Call this as often as possible from the main loop. At 9600
/// baud a byte arrives roughly every 1 ms.
///
///////////////////////////////////////////////////////////////
void GPS_Poll(void)
{
    uint32_t isr = huart3.Instance->ISR;

    // Recover from overrun / noise / framing errors, otherwise RX stalls
    if (isr & (USART_ISR_ORE | USART_ISR_NE | USART_ISR_FE))
    {
        __HAL_UART_CLEAR_FLAG(&huart3, UART_CLEAR_OREF | UART_CLEAR_NEF | UART_CLEAR_FEF);
        gps_err_count++;
        nmea_line_idx = 0;          // current line is corrupted, resync on next '\n'
    }

    if (!(isr & USART_ISR_RXNE_RXFNE))
        return;

    uint8_t byte = (uint8_t)(huart3.Instance->RDR & 0xFF);
    gps_rx_count++;

#if GPS_DEBUG_CAPTURE
    if (HAL_GetTick() > GPS_CAP_DELAY_MS && gps_cap_idx < GPS_CAP_SIZE)
        gps_cap[gps_cap_idx++] = byte;
#endif

    if (byte == '\r')
        return;  // ignore, wait for \n

    if (byte == '\n')
    {
        if (nmea_line_idx > 0 && !nmea_line_ready)
        {
            nmea_line[nmea_line_idx] = '\0';
            memcpy(nmea_line_snapshot, nmea_line, nmea_line_idx + 1);
            nmea_line_ready = 1;
        }
        nmea_line_idx = 0;
        return;
    }

    // Guard against overflow / line garbage (e.g. noise before first '$')
    if (nmea_line_idx >= GPS_LINE_BUFFER_SIZE - 1)
    {
        nmea_line_idx = 0;  // drop the malformed line and resync on next '\n'
        return;
    }

    nmea_line[nmea_line_idx++] = (char)byte;
}


//----------------------------------  DATA PARSING  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_Process
///
/// Description: Call from the main loop right after
/// GPS_Poll(). If a complete sentence is ready, parses it and
/// clears the ready flag.
///
///////////////////////////////////////////////////////////////
void GPS_Process(void)
{
    if (!nmea_line_ready)
        return;

    if (nmea_line_snapshot[0] == '$')
    {
#if GPS_LOG_ENABLE
        GPS_LogLine(nmea_line_snapshot);
#endif
        GPS_ParseLine(nmea_line_snapshot);
    }

    nmea_line_ready = 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseLine
///
/// Description: Validates the NMEA checksum of a single
/// sentence then dispatches on the 3-letter sentence type, so
/// both $GP... and $GN... (and $GL... for GSV) are handled.
///
/// Inputs:
/// sentence - Null-terminated NMEA sentence string
///
///////////////////////////////////////////////////////////////
void GPS_ParseLine(char *sentence)
{
    if (GPS_VerifyChecksum(sentence) != 0)
        return; // Discard corrupted sentence

    if (strlen(sentence) < 6)
        return;

    const char *type = sentence + 3;

    if      (strncmp(type, "GGA", 3) == 0) GPS_ParseGGA(sentence, &gps_data);
    else if (strncmp(type, "RMC", 3) == 0) GPS_ParseRMC(sentence, &gps_data);
    else if (strncmp(type, "GSA", 3) == 0) GPS_ParseGSA(sentence, &gps_data);
    else if (strncmp(type, "GSV", 3) == 0) GPS_ParseGSV(sentence, &gps_data);
    // $GPVTG, $GPGLL and $PSTM... are ignored: RMC/GGA already carry that data
}

///////////////////////////////////////////////////////////////
/// Function: GPS_VerifyChecksum
///
/// Description: Validates the XOR checksum appended to an
/// NMEA sentence in the form $...*XX.
///
/// Outputs:
/// 0 if checksum is valid; -1 otherwise
///
///////////////////////////////////////////////////////////////
int GPS_VerifyChecksum(const char *sentence)
{
    if (sentence == NULL || sentence[0] != '$')
        return -1;

    const char *p    = sentence + 1;
    uint8_t    calc  = 0;

    while (*p != '\0' && *p != '*')
    {
        calc ^= (uint8_t)(*p);
        p++;
    }

    if (*p != '*')
        return -1;

    uint8_t received = (uint8_t)strtol(p + 1, NULL, 16);

    return (calc == received) ? 0 : -1;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SplitFields (internal)
///
/// Description: Splits a sentence in place on ',' and drops
/// the "*XX" checksum. Unlike strtok, empty fields (",,") are
/// kept as empty strings, so field numbers never shift.
///
/// Inputs:
/// buf        - Writable copy of the sentence
/// fields     - Array to receive pointers to each field
/// max_fields - Size of fields[]
///
/// Outputs:
/// Number of fields found
///
///////////////////////////////////////////////////////////////
static int GPS_SplitFields(char *buf, char *fields[], int max_fields)
{
    char *star = strchr(buf, '*');
    if (star)
        *star = '\0';

    int n = 0;
    fields[n++] = buf;

    for (char *p = buf; *p != '\0' && n < max_fields; p++)
    {
        if (*p == ',')
        {
            *p = '\0';
            fields[n++] = p + 1;
        }
    }
    return n;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseTime (internal)
///
/// Description: Parses hhmmss.sss into the data structure.
///
///////////////////////////////////////////////////////////////
static void GPS_ParseTime(const char *str, GPS_Data_t *data)
{
    if (str == NULL || strlen(str) < 6)
        return;

    data->hours   = (uint8_t)((str[0] - '0') * 10 + (str[1] - '0'));
    data->minutes = (uint8_t)((str[2] - '0') * 10 + (str[3] - '0'));
    data->seconds = (uint8_t)((str[4] - '0') * 10 + (str[5] - '0'));

    data->milliseconds = 0;
    if (str[6] == '.')
        data->milliseconds = (uint16_t)atoi(str + 7);
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseDate (internal)
///
/// Description: Parses ddmmyy into the data structure and sets
/// time_valid. Before the module decodes time from a
/// satellite it reports its built-in default date (2014), so
/// any year before 2020 is treated as "not yet known".
///
///////////////////////////////////////////////////////////////
static void GPS_ParseDate(const char *str, GPS_Data_t *data)
{
    if (str == NULL || strlen(str) < 6)
        return;

    data->day   = (uint8_t)((str[0] - '0') * 10 + (str[1] - '0'));
    data->month = (uint8_t)((str[2] - '0') * 10 + (str[3] - '0'));
    data->year  = (uint16_t)(2000 + (str[4] - '0') * 10 + (str[5] - '0'));

    data->time_valid = (data->year >= 2020) ? 1 : 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_NMEAToDecimal
///
/// Description: Converts an NMEA coordinate string in
/// ddmm.mmmm or dddmm.mmmm format to signed decimal degrees.
///
/// Inputs:
/// str        - NMEA coordinate field string
/// hemisphere - 'N','S','E', or 'W'
///
/// Outputs:
/// Signed decimal degrees (negative for S or W)
///
///////////////////////////////////////////////////////////////
float GPS_NMEAToDecimal(const char *str, char hemisphere)
{
    if (str == NULL || str[0] == '\0')
        return 0.0f;

    float  raw     = (float)atof(str);
    int    degrees = (int)(raw / 100.0f);
    float  minutes = raw - (degrees * 100.0f);
    float  decimal = (float)degrees + (minutes / 60.0f);

    if (hemisphere == 'S' || hemisphere == 'W')
        decimal = -decimal;

    return decimal;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseGGA
///
/// Sentence format (field numbers):
/// $GPGGA,1 time,2 lat,3 N/S,4 lon,5 E/W,6 fix,7 sats,8 hdop,
///        9 alt,10 M,11 geoid sep,12 M,13 age,14 station*cs
///
/// Time, fix quality, satellites and HDOP are always stored so
/// acquisition can be watched before a fix. Position is only
/// stored once fix > 0.
///
///////////////////////////////////////////////////////////////
int GPS_ParseGGA(char *sentence, GPS_Data_t *data)
{
    char  buf[GPS_LINE_BUFFER_SIZE];
    char *f[GPS_MAX_FIELDS];

    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    if (GPS_SplitFields(buf, f, GPS_MAX_FIELDS) < 10)
        return -1;

    GPS_ParseTime(f[1], data);

    uint8_t fix = (uint8_t)atoi(f[6]);
    data->fix_quality = fix;
    data->satellites  = (uint8_t)atoi(f[7]);
    data->hdop        = (f[8][0] != '\0') ? (float)atof(f[8]) : 99.0f;

    if (fix == GPS_FIX_NONE)
    {
        data->valid = 0;
        return -1;
    }

    data->latitude   = GPS_NMEAToDecimal(f[2], f[3][0]);
    data->longitude  = GPS_NMEAToDecimal(f[4], f[5][0]);
    data->altitude   = (float)atof(f[9]);
    data->valid      = 1;
    data->data_ready = 1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseRMC
///
/// Sentence format (field numbers):
/// $GPRMC,1 time,2 A/V,3 lat,4 N/S,5 lon,6 E/W,7 speed (kn),
///        8 course,9 date ddmmyy,10 mag var,11 E/W,12 mode*cs
///
/// Date is always stored (sets time_valid). Speed and course
/// are only stored when status is 'A' (active).
///
///////////////////////////////////////////////////////////////
int GPS_ParseRMC(char *sentence, GPS_Data_t *data)
{
    char  buf[GPS_LINE_BUFFER_SIZE];
    char *f[GPS_MAX_FIELDS];

    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    if (GPS_SplitFields(buf, f, GPS_MAX_FIELDS) < 10)
        return -1;

    GPS_ParseTime(f[1], data);
    GPS_ParseDate(f[9], data);

    if (f[2][0] != 'A')
    {
        data->valid = 0;
        return -1;
    }

    data->speed_knots = (float)atof(f[7]);
    data->speed_mps   = data->speed_knots * 0.514444f;
    data->course      = (float)atof(f[8]);

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseGSA
///
/// Sentence format (field numbers):
/// $GNGSA,1 A/M,2 mode,3..14 sat IDs used,15 PDOP,16 HDOP,
///        17 VDOP*cs
///
/// Teseo sends one GSA per constellation; the fix mode and DOP
/// values are the same in each, so the last one wins.
///
///////////////////////////////////////////////////////////////
int GPS_ParseGSA(char *sentence, GPS_Data_t *data)
{
    char  buf[GPS_LINE_BUFFER_SIZE];
    char *f[GPS_MAX_FIELDS];

    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    if (GPS_SplitFields(buf, f, GPS_MAX_FIELDS) < 18)
        return -1;

    data->fix_mode = (uint8_t)atoi(f[2]);
    data->pdop     = (f[15][0] != '\0') ? (float)atof(f[15]) : 99.0f;
    data->vdop     = (f[17][0] != '\0') ? (float)atof(f[17]) : 99.0f;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseGSV
///
/// Sentence format (field numbers):
/// $GPGSV,1 total msgs,2 msg #,3 sats in view,
///        then up to 4 groups of: ID, elevation, azimuth, SNR
///
/// Builds the sats[] table. When message 1 of a constellation
/// arrives, that constellation's old entries are cleared, so the
/// table always reflects the latest full set. SNR is C/N0 in
/// dB-Hz: 35-50 is healthy, below ~25 is too weak to use.
///
///////////////////////////////////////////////////////////////
int GPS_ParseGSV(char *sentence, GPS_Data_t *data)
{
    char  buf[GPS_LINE_BUFFER_SIZE];
    char *f[GPS_MAX_FIELDS];

    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    int n = GPS_SplitFields(buf, f, GPS_MAX_FIELDS);
    if (n < 4)
        return -1;

    char    system  = sentence[2];          // 'P' = GPS, 'L' = GLONASS
    uint8_t msg_num = (uint8_t)atoi(f[2]);
    uint8_t in_view = (uint8_t)atoi(f[3]);

    if (system == 'L') data->glo_in_view  = in_view;
    else               data->sats_in_view = in_view;

    // First message of a new set: drop this constellation's old entries
    if (msg_num == 1)
    {
        uint8_t keep = 0;
        for (uint8_t i = 0; i < data->sat_count; i++)
        {
            if (data->sats[i].system != system)
                data->sats[keep++] = data->sats[i];
        }
        data->sat_count = keep;
    }

    // Up to 4 satellites per message, starting at field 4
    for (int i = 4; i < n; i += 4)
    {
        if (f[i][0] == '\0')
            continue;               // empty slot
        if (data->sat_count >= GPS_MAX_SATS)
            break;

        GPS_SatInfo_t *s = &data->sats[data->sat_count++];
        s->system    = system;
        s->prn       = (uint8_t)atoi(f[i]);
        s->elevation = (i + 1 < n) ? (uint8_t)atoi(f[i + 1])  : 0;
        s->azimuth   = (i + 2 < n) ? (uint16_t)atoi(f[i + 2]) : 0;
        s->snr       = (i + 3 < n) ? (uint8_t)atoi(f[i + 3])  : 0;   // empty = 0 = not tracked
    }

    GPS_UpdateSnrMax(data);
    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_UpdateSnrMax (internal)
///
/// Description: Recomputes the strongest C/N0 in the table.
/// Handy single number to watch while testing antennas.
///
///////////////////////////////////////////////////////////////
static void GPS_UpdateSnrMax(GPS_Data_t *data)
{
    uint8_t best = 0;
    for (uint8_t i = 0; i < data->sat_count; i++)
    {
        if (data->sats[i].snr > best)
            best = data->sats[i].snr;
    }
    data->snr_max = best;
}


//----------------------------------  DATA ACCESS  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_GetData
///
/// Description: Copies the latest GPS_Data_t into the caller's
/// buffer if a new fix is available, then clears the
/// data_ready flag. For diagnostics before a fix (satellites in
/// view, SNR, time), read gps_data directly.
///
/// Outputs:
/// 0 if new valid data was copied; -1 if no new data
///
///////////////////////////////////////////////////////////////
int GPS_GetData(GPS_Data_t *out)
{
    if (!gps_data.data_ready || !gps_data.valid)
        return -1;

    memcpy(out, &gps_data, sizeof(GPS_Data_t));
    gps_data.data_ready = 0;

    return 0;
}


//----------------------------------  COMMAND TRANSMIT  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_SendCommand
///
/// Description: Transmits a full NMEA command (blocking). The
/// caller must include "$", checksum and "\r\n". See UM2229
/// for the $PSTM command set.
///
/// Outputs:
/// 0 on success; -1 on UART transmit failure
///
///////////////////////////////////////////////////////////////
int GPS_SendCommand(const char *cmd)
{
    if (cmd == NULL)
        return -1;

    uint16_t len = (uint16_t)strlen(cmd);

    HAL_StatusTypeDef status =
        HAL_UART_Transmit(&huart3, (uint8_t *)cmd, len, 200);

    return (status == HAL_OK) ? 0 : -1;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SendNMEA
///
/// Description: Wraps a command body with "$", the XOR
/// checksum and "\r\n", then sends it.
/// Example: GPS_SendNMEA("PSTMSETPAR,1303,1.0");
///
/// Inputs:
/// body - Command without '$' and without '*XX'
///
///////////////////////////////////////////////////////////////
int GPS_SendNMEA(const char *body)
{
    if (body == NULL)
        return -1;

    uint8_t cs = 0;
    for (const char *p = body; *p; p++)
        cs ^= (uint8_t)*p;

    char cmd[96];
    snprintf(cmd, sizeof(cmd), "$%s*%02X\r\n", body, cs);
    return GPS_SendCommand(cmd);
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SetBaudRate
///
/// Description: Sets the module's UART baud rate (CDB 102),
/// saves it, reboots the module and reconfigures huart3 to
/// match. Supported values: 4800, 9600, 38400, 115200.
/// NOTE: without backup power on V_BCKP the LIV3R returns to
/// 9600 on every power-up, so call this on every boot if used.
///
/// Outputs:
/// 0 on success; -1 on unsupported rate or transmit failure
///
///////////////////////////////////////////////////////////////
int GPS_SetBaudRate(uint32_t baud)
{
    const char *cmd;
    switch (baud)
    {
        case 4800:   cmd = "$PSTMSETPAR,1102,0x4*65\r\n"; break;
        case 9600:   cmd = "$PSTMSETPAR,1102,0x5*64\r\n"; break;
        case 38400:  cmd = "$PSTMSETPAR,1102,0x8*69\r\n"; break;
        case 115200: cmd = "$PSTMSETPAR,1102,0xA*10\r\n"; break;
        default:     return -1;
    }

    if (GPS_SendCommand(cmd) != 0)
        return -1;
    HAL_Delay(50);

    if (GPS_SendCommand("$PSTMSAVEPAR*58\r\n") != 0)
        return -1;
    HAL_Delay(100);

    if (GPS_SoftReset() != 0)
        return -1;
    HAL_Delay(100);

    huart3.Init.BaudRate = baud;
    return (HAL_UART_Init(&huart3) == HAL_OK) ? 0 : -1;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SetUpdateRate
///
/// Description: Sets the GNSS fix period (CDB 303, seconds).
/// Above 1 Hz the NMEA output needs a faster baud rate than
/// 9600, so raise the baud rate first.
///
/// Outputs:
/// 0 on success; -1 on unsupported rate or transmit failure
///
///////////////////////////////////////////////////////////////
int GPS_SetUpdateRate(uint8_t rate_hz)
{
    const char *period;
    switch (rate_hz)
    {
        case 1:  period = "1.0"; break;
        case 2:  period = "0.5"; break;
        case 5:  period = "0.2"; break;
        case 10: period = "0.1"; break;
        default: return -1;
    }

    char body[40];
    snprintf(body, sizeof(body), "PSTMSETPAR,1303,%s", period);
    return GPS_SendNMEA(body);
}


//----------------------------------  DEBUG  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_DebugDump
///
/// Description: Prints raw received bytes and UART error flags.
/// Use instead of GPS_Poll() only for wiring/baud checks.
///
///////////////////////////////////////////////////////////////
void GPS_DebugDump(void)
{
    uint32_t isr = huart3.Instance->ISR;

    if (isr & (USART_ISR_ORE | USART_ISR_FE | USART_ISR_NE))
    {
        printf("[ERR ORE=%lu FE=%lu NE=%lu]\r\n",
               (isr & USART_ISR_ORE) ? 1UL : 0UL,
               (isr & USART_ISR_FE)  ? 1UL : 0UL,
               (isr & USART_ISR_NE)  ? 1UL : 0UL);
        __HAL_UART_CLEAR_FLAG(&huart3, UART_CLEAR_OREF | UART_CLEAR_FEF | UART_CLEAR_NEF);
    }

    if (isr & USART_ISR_RXNE_RXFNE)
    {
        uint8_t b = (uint8_t)(huart3.Instance->RDR & 0xFF);
        printf("%c", (b >= 0x20 && b < 0x7F) ? b : '.');
        if (b == '\n') printf("\r\n");
    }
}
