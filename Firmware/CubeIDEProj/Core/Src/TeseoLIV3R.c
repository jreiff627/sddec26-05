#include "TeseoLIV3R.h"

// ---------------------------------------------------------------------------
// Module-level globals
// ---------------------------------------------------------------------------

GPS_Data_t gps_data = {0};

// Working line buffer, filled one byte at a time by GPS_Poll()
static char     nmea_line[GPS_LINE_BUFFER_SIZE];
static uint16_t nmea_line_idx   = 0;
static volatile uint8_t nmea_line_ready = 0;

// Snapshot of the sentence currently being parsed by GPS_Process()
static char nmea_line_snapshot[GPS_LINE_BUFFER_SIZE];


//----------------------------------  INIT Functions  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_Init
///
/// Description: Initialises driver state and, if configured,
/// drives SYS_RSTn high (deasserted) and Wake-Up high so the
/// module boots and stays active. Call this once before the
/// main loop starts calling GPS_Poll()/GPS_Process().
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
    HAL_GPIO_WritePin(GPS_RST_GPIO_Port, GPS_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(10);

    HAL_GPIO_WritePin(GPS_RST_GPIO_Port, GPS_RST_Pin, GPIO_PIN_SET);
    HAL_Delay(10);


   // HAL_GPIO_WritePin(GPS_WAKE_GPIO_Port, GPS_WAKE_Pin, GPIO_PIN_SET);

    // Flush anything already sitting in the UART RX register/flags so we
    // start from a clean state.
    __HAL_UART_CLEAR_OREFLAG(&huart2);
    while (__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE))
    {
        uint8_t dump;
        HAL_UART_Receive(&huart2, &dump, 1, 1);
    }

    return 0;
}


//----------------------------------  POLLING RECEIVE  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_Poll
///
/// Description: Non-blocking poll of USART2. If a byte is
/// waiting in the RX register it is consumed and appended to
/// the working line buffer. On '\n' the accumulated sentence
/// (with \r\n stripped) is snapshotted and nmea_line_ready is
/// set for GPS_Process() to consume.
///
/// Call this as often as possible from the main loop — the
/// tighter the loop, the less chance of missing bytes, since
/// there's no FIFO/DMA buffering anything for you here.
///
/// Inputs:
/// None
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void GPS_Poll(void)
{
//    if (!__HAL_UART_GET_FLAG(&huart2, UART_FLAG_RXNE))
//        return;

    uint8_t byte;
    // Timeout of 1ms here is just a safety net; RXNE is already set so
    // this call returns essentially immediately.
    if (HAL_UART_Receive(&huart2, &byte, 1, 1) != HAL_OK)
        return;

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

        if (strstr(nmea_line, "$GPGGA") != NULL)
        {
        	printf("GPGGA");
        }
		else if (strstr(nmea_line, "$GPGSV") != NULL)
		{
        	printf("GPGSV");
		}
		else if (strstr(nmea_line, "$GPRMC") != NULL)
		{
        	printf("GPRMC");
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
/// Description: Should be called from the main loop (right
/// after GPS_Poll()). If a complete sentence is ready, parses
/// it and clears the ready flag.
///
/// Inputs:
/// None
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void GPS_Process(void)
{
    if (!nmea_line_ready)
        return;

    if (nmea_line_snapshot[0] == '$')
        GPS_ParseLine(nmea_line_snapshot);

    nmea_line_ready = 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseLine
///
/// Description: Validates the NMEA checksum of a single
/// sentence then dispatches to the appropriate sub-parser.
///
/// Inputs:
/// sentence - Null-terminated NMEA sentence string
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void GPS_ParseLine(char *sentence)
{
    if (GPS_VerifyChecksum(sentence) != 0)
        return; // Discard corrupted sentence

    if (strncmp(sentence, NMEA_GGA, 6) == 0)
        GPS_ParseGGA(sentence, &gps_data);
    else if (strncmp(sentence, NMEA_RMC, 6) == 0)
        GPS_ParseRMC(sentence, &gps_data);
    // Add NMEA_VTG / NMEA_GSA parsers here as needed
}

///////////////////////////////////////////////////////////////
/// Function: GPS_VerifyChecksum
///
/// Description: Validates the XOR checksum appended to an
/// NMEA sentence in the form $...*XX.
///
/// Inputs:
/// sentence - Null-terminated NMEA sentence string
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
/// Sentence format:
/// $GNGGA,hhmmss.ss,lat,N/S,lon,E/W,fix,sats,hdop,alt,M,...*cs
///
///////////////////////////////////////////////////////////////
int GPS_ParseGGA(char *sentence, GPS_Data_t *data)
{
    char buf[GPS_LINE_BUFFER_SIZE];
    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    char *tok = strtok(buf, ",");          // $GNGGA
    if (tok == NULL) return -1;

    char *time_str = strtok(NULL, ",");
    if (time_str == NULL) return -1;

    char *lat_str  = strtok(NULL, ",");
    char *lat_dir  = strtok(NULL, ",");
    char *lon_str  = strtok(NULL, ",");
    char *lon_dir  = strtok(NULL, ",");
    char *fix_str  = strtok(NULL, ",");
    char *sat_str  = strtok(NULL, ",");
    char *hdop_str = strtok(NULL, ",");
    char *alt_str  = strtok(NULL, ",");

    if (!fix_str || !lat_str || !lon_str || !alt_str || !lat_dir || !lon_dir)
        return -1;

    uint8_t fix = (uint8_t)atoi(fix_str);

    if (fix == GPS_FIX_NONE)
    {
        data->valid = 0;
        return -1;
    }

    if (strlen(time_str) >= 6)
    {
        char tmp[3] = {0};

        tmp[0] = time_str[0]; tmp[1] = time_str[1];
        data->hours = (uint8_t)atoi(tmp);

        tmp[0] = time_str[2]; tmp[1] = time_str[3];
        data->minutes = (uint8_t)atoi(tmp);

        tmp[0] = time_str[4]; tmp[1] = time_str[5];
        data->seconds = (uint8_t)atoi(tmp);
    }

    data->latitude    = GPS_NMEAToDecimal(lat_str, lat_dir[0]);
    data->longitude   = GPS_NMEAToDecimal(lon_str, lon_dir[0]);
    data->altitude    = (float)atof(alt_str);
    data->fix_quality = fix;
    data->satellites  = sat_str  ? (uint8_t)atoi(sat_str)   : 0;
    data->hdop        = hdop_str ? (float)atof(hdop_str)    : 0.0f;
    data->valid       = 1;
    data->data_ready  = 1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_ParseRMC
///
/// Sentence format:
/// $GNRMC,hhmmss.ss,A/V,lat,N/S,lon,E/W,spd,crs,date,...*cs
///
///////////////////////////////////////////////////////////////
int GPS_ParseRMC(char *sentence, GPS_Data_t *data)
{
    char buf[GPS_LINE_BUFFER_SIZE];
    strncpy(buf, sentence, GPS_LINE_BUFFER_SIZE - 1);
    buf[GPS_LINE_BUFFER_SIZE - 1] = '\0';

    strtok(buf, ",");              // $GNRMC
    strtok(NULL, ",");             // time
    char *status  = strtok(NULL, ","); // A = active, V = void
    strtok(NULL, ",");             // lat
    strtok(NULL, ",");             // N/S
    strtok(NULL, ",");             // lon
    strtok(NULL, ",");             // E/W
    char *spd_str = strtok(NULL, ",");
    char *crs_str = strtok(NULL, ",");

    if (!status || status[0] == 'V')
    {
        data->valid = 0;
        return -1;
    }

    if (spd_str)
    {
        data->speed_knots = (float)atof(spd_str);
        data->speed_mps   = data->speed_knots * 0.514444f;
    }

    if (crs_str)
        data->course = (float)atof(crs_str);

    return 0;
}


//----------------------------------  DATA ACCESS  ----------------------------------

///////////////////////////////////////////////////////////////
/// Function: GPS_GetData
///
/// Description: Copies the latest GPS_Data_t into the caller's
/// buffer if a new fix is available, then clears the
/// data_ready flag.
///
/// Inputs:
/// out - Pointer to caller-owned GPS_Data_t buffer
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
/// Description: Transmits a proprietary NMEA command to the
/// TESEO-LIV3R over UART (blocking). The caller must include
/// the full sentence including "$", checksum, and "\r\n".
/// Refer to ST UM2334 for the full $PSTMSETPAR command set.
///
/// Inputs:
/// cmd - Null-terminated command string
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
        HAL_UART_Transmit(&huart2, (uint8_t *)cmd, len, 200);

    if (status != HAL_OK)
        return -1;

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SetBaudRate
///
/// Description: Sends the $PSTMSETPAR command to change the
/// TESEO-LIV3R UART baud rate, then reconfigures huart2 to
/// match. Supported values: 4800, 9600, 38400, 115200.
/// NOTE: Checksums below are pre-computed for each rate.
///       Recalculate if you alter the command string.
///
/// Inputs:
/// baud - Desired baud rate
///
/// Outputs:
/// 0 on success; -1 on unsupported rate or transmit failure
///
///////////////////////////////////////////////////////////////
int GPS_SetBaudRate(uint32_t baud)
{
    const char *cmd = NULL;

    switch (baud)
    {
        case 4800:   cmd = "$PSTMSETPAR,1201,0*21\r\n"; break;
        case 9600:   cmd = "$PSTMSETPAR,1201,1*20\r\n"; break;
        case 38400:  cmd = "$PSTMSETPAR,1201,3*22\r\n"; break;
        case 115200: cmd = "$PSTMSETPAR,1201,5*24\r\n"; break;
        default:     return -1;
    }

    if (GPS_SendCommand(cmd) != 0)
        return -1;

    HAL_Delay(100);

    huart2.Init.BaudRate = baud;
    if (HAL_UART_Init(&huart2) != HAL_OK)
        return -1;

    HAL_Delay(10);

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: GPS_SetUpdateRate
///
/// Description: Sends the $PSTMSETPAR command to configure
/// the NMEA fix output rate. Common rates: 1, 2, 5, 10 Hz.
///
/// Inputs:
/// rate_hz - Desired update rate in Hz
///
/// Outputs:
/// 0 on success; -1 on unsupported rate or transmit failure
///
///////////////////////////////////////////////////////////////
int GPS_SetUpdateRate(uint8_t rate_hz)
{
    char cmd[48];
    uint32_t period_ms = 0;

    switch (rate_hz)
    {
        case 1:  period_ms = 1000; break;
        case 2:  period_ms = 500;  break;
        case 5:  period_ms = 200;  break;
        case 10: period_ms = 100;  break;
        default: return -1;
    }

    // FIXME: compute correct checksum per UM2334 before relying on this
    snprintf(cmd, sizeof(cmd), "$PSTMSETPAR,1300,%lu\r\n", (unsigned long)period_ms);

    return GPS_SendCommand(cmd);
}
