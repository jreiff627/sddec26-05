/**
 * USBCommunication.c - C Backend for OSCAR
 *
 * This module acts as a hardware abstraction layer between the Electron
 * frontend and the drone's USB/serial interface. It is designed as an API
 * so that the frontend can call functions to populate and update values.
 *
 * It is compiled as a native Node.js addon (.node) via node-gyp, and
 * exposes the following functions to JavaScript through the Node-API layer:
 *   - populateAll()        — fetch all values for a given page
 *   - updateValue()        — send a single updated setting to the hardware
 *   - startStreaming()     — begin streaming quaternion data from the drone
 *   - stopStreaming()      — halt streaming and clean up the stream thread
 *   - getNextStreamPacket()— dequeue the next buffered stream packet
 *
 * Communication uses a custom binary packet protocol over serial:
 *   [2B header][4B length][payload][2B CRC-16/CCITT]
 *
 * Two separate COM ports are used:
 *   - Command port  (verified_port):  all request/response commands
 *   - Stream port   (stream_port):    high-frequency read-only data stream
 *
 * To compile standalone for testing:
 *   gcc -o test.exe USBCommunication.c -lserialport -lsetupapi
 */

#pragma region Includes And Defines

/* libserialport — cross-platform serial port access */
#include <libserialport.h>

/* Standard C libraries */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* Used for Error Log Forwarding */
#include <stdarg.h>

/* Windows threading and synchronization primitives */
#include <windows.h>

/* Serial port configuration */
#define BAUD_RATE       115200
#define DATA_BITS       8
#define STOP_BITS       1

/* Read buffer and retry limits */
#define READ_BUFFER_SIZE 1024
#define MAX_RETRIES      3

/* Special firmware response codes */
#define FW_CRC_ERROR        0xFFFE  /* Firmware signals it received a bad CRC */
#define STREAM_STOP_COMMAND 0x8501  /* Header sent to halt the quaternion stream */

/** Stream packets arrive at a high rate, so only one is forwarded to the log
 * queue per interval (packets are still queued for JS and printf'd every time). */
#define STREAM_LOG_INTERVAL_MS 60000

#define FW_TEST_TIMEOUT_MS 30000 /* Additional time to run tests*/
#define FW_TEST_COMMAND 0x8700 /* Runs FW unit tests */
#define DEFAULT_RESPONSE_TIMEOUT_MS 1000


typedef enum { LOG_SOURCE_SW = 0, LOG_SOURCE_FW = 1 } LogSource;
typedef enum { LOG_LEVEL_INFO = 0, LOG_LEVEL_WARNING = 1, LOG_LEVEL_ERROR = 2, LOG_LEVEL_TIMING = 3 } LogLevel;

#pragma endregion


#pragma region Forward Declaration
/*Listed here so Node-API wrappers below can reference the C functions
 * without requiring a specific definition order.*/

char* populateAll(const char* command);
char* updateValue(const char* command, const char* payload);
int   startStreaming(const char* command);
int   stopStreaming();
char* getNextStreamPacket();
int   send_stop_command(struct sp_port* port);
void  stream_queue_push(const char* json, int block);
char* getNextLogPacket();
void log_event(LogSource source, LogLevel level, const char* format, ...);

#pragma endregion


#pragma region State Variables

/** Command port state:
 * verified_port is found once via COM port handshake and reused for all
 * subsequent request/response commands. port_verified acts as a lazy-init
 * flag so the handshake only runs once per session (or after a comm failure). */
static char verified_port[64] = {0};
static int  port_verified     = 0;
static const char* NO_COM_PORT =
    "{ \"ERROR\": \"No device detected. Consider reconnecting device\" }";

/** Stream port state:
 * The stream port is a separate COM port dedicated to high-frequency read-only
 * data. It is opened by the stream thread and must not be shared with commands. */
static char             stream_port[64]        = {0};
static int              stream_port_verified   = 0;
static HANDLE           stream_thread_handle   = NULL;
static volatile int     stream_running         = 0;
static unsigned short   stream_header          = 0;
static struct sp_port*  stream_port_handle     = NULL;
static HANDLE           stream_port_mutex      = NULL;
static volatile int     stream_in_loop         = 0;

/** Stream packet queue:
 * A fixed-size circular buffer of heap-allocated JSON strings produced by the
 * stream thread and consumed by getNextStreamPacket(). Access is serialized
 * via stream_queue_mutex to prevent data races between the thread and JS calls. */
#define STREAM_QUEUE_SIZE 64
static char*        stream_queue[STREAM_QUEUE_SIZE];
static volatile int stream_queue_head = 0;  /* write index */
static volatile int stream_queue_tail = 0;  /* read index  */
static HANDLE       stream_queue_mutex = NULL;

static unsigned short stream_stop_header = STREAM_STOP_COMMAND;
static volatile int stream_block_on_full = 0;

#pragma endregion


#pragma region Node-API 


/** 
 * These wrapper functions translate between JavaScript types and C types.
 * Each wrapper extracts its arguments from the JS call, invokes the
 * corresponding C function, and returns the result as a JS-compatible value.
 *
 * NOTE: This section requires Node.js / Electron to compile. Comment it out
 * when building the standalone test binary with plain gcc.
 */

#include <node_api.h>

/**
 * JS: populateAll(command: string) -> string | null
 * Fetches all current values for the page identified by `command`.
 */
napi_value PopulateAll(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    size_t str_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &str_size);
    char* command = (char*)malloc(str_size + 1);
    if (!command) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_get_value_string_utf8(env, args[0], command, str_size + 1, &str_size);

    char* result = populateAll(command);
    free(command);

    if (result == NULL) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    napi_value return_val;
    napi_create_string_utf8(env, result, NAPI_AUTO_LENGTH, &return_val);
    free(result);
    return return_val;
}

/**
 * JS: updateValue(command: string, payload: string) -> string | null
 * Sends an updated setting value to the hardware.
 */
napi_value UpdateValue(napi_env env, napi_callback_info info) {
    size_t argc = 2;
    napi_value args[2];
    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    if (argc < 2) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    size_t command_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &command_size);
    char* command = (char*)malloc(command_size + 1);
    if (!command) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_get_value_string_utf8(env, args[0], command, command_size + 1, &command_size);

    size_t payload_size;
    napi_get_value_string_utf8(env, args[1], NULL, 0, &payload_size);
    char* payload = (char*)malloc(payload_size + 1);
    if (!payload) {
        free(command);
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_get_value_string_utf8(env, args[1], payload, payload_size + 1, &payload_size);

    char* result = updateValue(command, payload);
    free(command);
    free(payload);

    if (result == NULL) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    napi_value return_val;
    napi_create_string_utf8(env, result, NAPI_AUTO_LENGTH, &return_val);
    free(result);
    return return_val;
}

/**
 * JS: startStreaming(command: string) -> boolean
 * Starts the stream thread and begins pushing quaternion packets to the queue.
 */
napi_value StartStreaming(napi_env env, napi_callback_info info) {
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    if (argc < 1) {
        napi_value false_val;
        napi_get_boolean(env, false, &false_val);
        return false_val;
    }

    size_t str_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &str_size);
    char* command = (char*)malloc(str_size + 1);
    if (!command) {
        napi_value false_val;
        napi_get_boolean(env, false, &false_val);
        return false_val;
    }
    napi_get_value_string_utf8(env, args[0], command, str_size + 1, &str_size);

    int success = startStreaming(command);
    free(command);

    napi_value return_val;
    napi_get_boolean(env, success != 0, &return_val);
    return return_val;
}

/**
 * JS: stopStreaming() -> boolean
 * Signals the stream thread to exit and cleans up all stream resources.
 */
napi_value StopStreaming(napi_env env, napi_callback_info info) {
    int success = stopStreaming();
    napi_value return_val;
    napi_get_boolean(env, success != 0, &return_val);
    return return_val;
}

/**
 * JS: getNextStreamPacket() -> string | null
 * Dequeues and returns the oldest buffered stream packet, or null if empty.
 */
napi_value GetNextStreamPacket(napi_env env, napi_callback_info info) {
    char* json = getNextStreamPacket();
    if (json == NULL) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_value return_val;
    napi_create_string_utf8(env, json, NAPI_AUTO_LENGTH, &return_val);
    free(json);
    return return_val;
}

/**
 * JS: getNextLogPacket() -> string | null
 * Dequeues and returns the oldest buffered log packet, or null if empty.
 */
napi_value GetNextLogPacket(napi_env env, napi_callback_info info) {
    char* json = getNextLogPacket();
    if (json == NULL) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_value return_val;
    napi_create_string_utf8(env, json, NAPI_AUTO_LENGTH, &return_val);
    free(json);
    return return_val;
}

/**
 * Registers all exported functions with Node.js when the addon is loaded.
 * This is the addon entry point called by NAPI_MODULE below.
 */
napi_value Init(napi_env env, napi_value exports) {
    napi_property_descriptor desc[] = {
        { "populateAll",         0, PopulateAll,         0, 0, 0, napi_default, 0 },
        { "updateValue",         0, UpdateValue,         0, 0, 0, napi_default, 0 },
        { "startStreaming",      0, StartStreaming,       0, 0, 0, napi_default, 0 },
        { "stopStreaming",       0, StopStreaming,        0, 0, 0, napi_default, 0 },
        { "getNextStreamPacket", 0, GetNextStreamPacket, 0, 0, 0, napi_default, 0 },
        { "getNextLogPacket",    0, GetNextLogPacket,    0, 0, 0, napi_default, 0 },
    };
    napi_define_properties(env, exports, 6, desc);
    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)

#pragma endregion


#pragma region Command Mapping


/**
 * Maps human-readable command strings (used by the JS layer) to the 2-byte
 * hex headers defined by the firmware protocol. Add new commands here as
 * the firmware expands. Returns 0xFFFF for unknown commands.
 */
unsigned short map_command(const char* command) {

    /* Connection test */
    if (strcmp(command, "GetConnection") == 0)              return 0x8000;

    /* Power & Battery — individual settings */
    // if (strcmp(command, "VoltMeterSource") == 0)            return 0x8001;
    // if (strcmp(command, "CurrentMeterSource") == 0)         return 0x8002;
    if (strcmp(command, "MinCellVoltage") == 0)             return 0x8003;
    if (strcmp(command, "WarningCellVoltage") == 0)         return 0x8004;
    if (strcmp(command, "BatteryCapacity") == 0)            return 0x8005;
    // if (strcmp(command, "VoltageCalibrationOffset") == 0)   return 0x8006;
    // if (strcmp(command, "CurrentScale") == 0)               return 0x8007;
    // if (strcmp(command, "CurrentOffset") == 0)              return 0x8008;

    /* Power & Battery — full page population */
    if (strcmp(command, "GetInitialValuesVolt") == 0)       return 0x8009;

    /* Power & Battery — live telemetry */
    if (strcmp(command, "GetPowerStateConnection") == 0)    return 0x800A;
    if (strcmp(command, "GetPowerStateBatVolt") == 0)       return 0x800B;
    if (strcmp(command, "GetPowerStatemAhUsed") == 0)       return 0x800C;
    if (strcmp(command, "GetPowerStateCurrentDraw") == 0)   return 0x800D;

    /* Setup & Ports — IMU / Magnetometer calibration */
    if (strcmp(command, "GetSetupPortPageData") == 0)       return 0x8100;
    if (strcmp(command, "GetAccelCal") == 0)                return 0x8101;
    if (strcmp(command, "GetGyroCal") == 0)                 return 0x8102;
    if (strcmp(command, "GetMagCal") == 0)                  return 0x8103;
    if (strcmp(command, "GetResetCalToDefault") == 0)       return 0x8104;
    if (strcmp(command, "GetSetAngleMode") == 0)            return 0x8105;

    // /* Configuration page */
    // if (strcmp(command, "GetConfigPageData") == 0)          return 0x8200;
    // if (strcmp(command, "SetGyroUpdateFreq") == 0)          return 0x8201;
    // if (strcmp(command, "SetAccelEnable") == 0)             return 0x8203;
    // if (strcmp(command, "SetBarometerEnable") == 0)         return 0x8204;
    // if (strcmp(command, "SetMagEnable") == 0)               return 0x8205;
    // if (strcmp(command, "SetRollDeg") == 0)                 return 0x8206;
    // if (strcmp(command, "SetPitchDeg") == 0)                return 0x8207;
    // if (strcmp(command, "SetYawDeg") == 0)                  return 0x8208;
    // if (strcmp(command, "SetMagAlign") == 0)                return 0x8209;
    // if (strcmp(command, "SetPilotName") == 0)               return 0x820Au;
    // if (strcmp(command, "SetDroneName") == 0)               return 0x820Bu;
    // if (strcmp(command, "SetGPSEnable") == 0)              return 0x820Cu;

    /* Home Page */
    if (strcmp(command, "GetHomePageData") == 0)                return 0x8200;
    if (strcmp(command, "GetFrimwareVersion") == 0)             return 0x8201;
    if (strcmp(command, "SetPilotName") == 0)                   return 0x8202;
    if (strcmp(command, "SetDroneName") == 0)                   return 0x8203;

    /* Motors Page */

    /* Motors — page population & general control */
    if (strcmp(command, "GetMotorPage") == 0)               return 0x8400;
    if (strcmp(command, "GetDShotSpeed") == 0)              return 0x8401;
    if (strcmp(command, "SetMotorStop") == 0)               return 0x8402;
    if (strcmp(command, "ReleaseMotorStop") == 0)           return 0x8403;
    if (strcmp(command, "SetUARTTelemetryLineEnabled") == 0) return 0x8404;
    if (strcmp(command, "SetUARTTelemetryLineDisabled") == 0) return 0x8405;
    if (strcmp(command, "SetMotorIdle") == 0)               return 0x840E;

    /* Motors — direction */
    if (strcmp(command, "SetMotorsRevered") == 0)           return 0x8406;
    if (strcmp(command, "SetMotorsDefault") == 0)           return 0x8407;

    /* Motors — individual throttle outputs */
    if (strcmp(command, "SetMotorOneThrottle") == 0)        return 0x8408;
    if (strcmp(command, "SetMotorTwoThrottle") == 0)        return 0x8409;
    if (strcmp(command, "SetMotorThreeThrottle") == 0)      return 0x840A;
    if (strcmp(command, "SetMotorFourThrottle") == 0)       return 0x840B;
    if (strcmp(command, "SetMotorThrottleMaster") == 0)     return 0x840F;

    /* Motors — enable / disable motor control mode */
    if (strcmp(command, "SetMotorControlEnable") == 0)      return 0x840C;
    if (strcmp(command, "SetMotorControlDisable") == 0)     return 0x840D;

    /* Streaming */
    if (strcmp(command, "StartStreamingQuaternionData") == 0) return 0x8500;
    if (strcmp(command, "StopStreamingQuaternionData") == 0)  return 0x8501;
    if (strcmp(command, "StartReceiverStreamData") == 0)      return 0x8502;
    if (strcmp(command, "StopReceiverStreamData") == 0)       return 0x8503;

    /* Motors - erpm*/
    if (strcmp(command, "StartERPMStream") == 0)              return 0x8506;
    if (strcmp(command, "StopERMPStream") == 0)               return 0x8507;

    /* Receiver Page */
    if (strcmp(command, "GetReceiverPage") == 0)               return 0x8600;
    if (strcmp(command, "SetStickMin") == 0)                   return 0x8601;
    if (strcmp(command, "SetStickCenter") == 0)                return 0x8602;
    if (strcmp(command, "SetStickMax") == 0)                   return 0x8603;
    
    /* Firmware unit tests */
    if (strcmp(command, "RunFirmwareTests") == 0)              return 0x8700;

    /* Logging Page */
    if (strcmp(command, "StartFlightLogStream") == 0)          return 0x8504;  /* e_StartFlightLogStream */
    if (strcmp(command, "StopFlightLogStream") == 0)           return 0x8505;  /* e_StopFlightLogStream  */
    if (strcmp(command, "GetFlightLogsSize") == 0)             return 0x8800;  /* e_GetFlightLogsSize    */
    if (strcmp(command, "ClearFlightLogs") == 0)               return 0x8801;  /* e_ClearFlightLogs      */

    return 0xFFFF;  /* Unknown command */
}

#pragma endregion


#pragma region Helper Functions

/**
 * Checks the return value of a libserialport call and aborts on any error.
 * Adapted from the official libserialport example repository.
 */
int check(enum sp_return result) {
    char* error_message;
    switch (result) {
        case SP_ERR_ARG:
            printf("Error: Invalid argument.\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Error: Invalid argument. - libserialport");
            abort();
        case SP_ERR_FAIL:
            error_message = sp_last_error_message();
            printf("Error: Failed: %s\n", error_message);
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Error: Failed: %s - libserialport", error_message);
            sp_free_error_message(error_message);
            abort();
        case SP_ERR_SUPP:
            printf("Error: Not supported.\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Error: Not supported. - libserialport");
            abort();
        case SP_ERR_MEM:
            printf("Error: Couldn't allocate memory.\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Error: Couldn't allocate memory. - libserialport");
            abort();
        case SP_OK:
        default:
            return result;
    }
}

/**
 * Computes a CRC-16/CCITT checksum over `length` bytes of `data`.
 * Both sender and receiver run this on each packet; a mismatch means
 * the packet was corrupted in transit and should be retried.
 */
uint16_t CRC_crc16_ccitt(uint8_t* data, uint16_t length) {
    uint16_t crc  = 0xFFFFu;
    uint16_t poly = 0x1021u;  /* Standard CCITT polynomial */

    for (uint16_t i = 0; i < length; i++) {
        crc ^= (data[i] << 8);
        for (uint8_t j = 0; j < 8; j++) {
            crc = (crc & 0x8000) ? (crc << 1) ^ poly : crc << 1;
        }
    }
    return crc;
}

/**
 * Returns 1 if `result` is NULL or contains an "ERROR" key, 0 otherwise.
 * Used to check whether write_to_port / populateAll calls failed.
 */
static int is_error_result(const char* result) {
    if (result == NULL) return 1;
    if (strstr(result, "\"ERROR\"") != NULL) return 1;
    return 0;
}

/**
  * Helps to print out timestamps
  */
static double now_ms(void) {
    LARGE_INTEGER f, c;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
}

/**
 * Formats `data` as a space-separated hex string and sends it to log_event as
 * a single entry. Used alongside the per-byte printf hex dumps so a whole
 * packet becomes one log entry instead of one entry per byte. The output is
 * truncated to fit inside log_event's message buffer.
 */
static void log_hex_bytes(LogSource source, LogLevel level,
                          const unsigned char* data, int length) {
    char hex[512];
    size_t pos = 0;
    for (int i = 0; i < length && pos + 3 < sizeof(hex); i++) {
        pos += snprintf(hex + pos, sizeof(hex) - pos, "%02X ", data[i]);
    }
    hex[pos] = '\0';
    log_event(source, level, "%s", hex);
}

#pragma endregion


#pragma region Port Interactions

/** 
 * Functions that directly open, configure, and communicate over serial ports.
 */

/**
 * Scans all available COM ports and sends a handshake packet to each one.
 * The first port that responds with `expected_ack` is written to `out_port_name`
 * and the function returns 1. Returns 0 if no matching port is found.
 *
 * Once a port is verified it is cached in verified_port
 * or stream_port this is not re-scanned until a communication failure occurs.
 *
 * @param handshake_header  2-byte header to send in the handshake packet.
 * @param expected_ack      2-byte response header that confirms a match.
 * @param out_port_name     Buffer to write the matched port name into.
 * @param max_len           Size of out_port_name buffer.
 * @param skip_port         Port name to skip (used to avoid re-testing the
 *                              already-verified command port when finding the stream port).
 */
int find_com_port(unsigned short handshake_header,
                  unsigned short expected_ack,
                  char* out_port_name,
                  size_t max_len,
                  const char* skip_port) {

    struct sp_port** port_list;
    if (sp_list_ports(&port_list) != SP_OK) {
        log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Failed to get ports list");
        printf("Failed to list ports\n");
        return 0;
    }

    for (int i = 0; port_list[i] != NULL; i++) {
        struct sp_port* port = port_list[i];
        const char* port_name = sp_get_port_name(port);

        if (skip_port && strcmp(port_name, skip_port) == 0) {
            printf("Skipping %s\n", port_name);
            log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Skipping %s", port_name);
            continue;
        }

        printf("Testing %s...\n", port_name);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Testing %s...", port_name);

        if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) continue;

        sp_set_baudrate(port, BAUD_RATE);
        sp_set_bits(port, DATA_BITS);
        sp_set_parity(port, SP_PARITY_NONE);
        sp_set_stopbits(port, STOP_BITS);

        /* Build handshake packet: [header 2B][length 4B][CRC 2B] */
        unsigned char packet[8];
        int index = 0;

        packet[index++] = (handshake_header >> 8) & 0xFF;
        packet[index++] =  handshake_header        & 0xFF;

        /* length field = payload length (0) + 2 bytes for CRC */
        uint32_t length = 2;
        packet[index++] = (length >> 24) & 0xFF;
        packet[index++] = (length >> 16) & 0xFF;
        packet[index++] = (length >>  8) & 0xFF;
        packet[index++] =  length         & 0xFF;

        uint16_t crc = CRC_crc16_ccitt(packet, index);
        packet[index++] = (crc >> 8) & 0xFF;
        packet[index++] =  crc        & 0xFF;

        sp_flush(port, SP_BUF_INPUT);
        sp_flush(port, SP_BUF_OUTPUT);

        int written = sp_blocking_write(port, packet, index, 500);
        if (written < 0) { sp_close(port); continue; }

        /* Read fixed-size header + length prefix (6 bytes) first */
        unsigned char response[64];
        int bytes_read = sp_blocking_read(port, response, 6, 1000);
        if (bytes_read != 6) {
            printf("Failed to read header/length\n");
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Failed to read header/length - Handshake Failed");
            sp_close(port);
            continue;
        }

        /* Parse the remaining byte count from the length field */
        uint32_t payload_crc_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];

        /* Read the rest of the packet */
        int remaining = payload_crc_length;
        int offset = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, response + offset, remaining, 1000);
            if (n <= 0) { printf("Failed to read remaining bytes\n"); log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Failed to read remaining bytes - Handshake Failed"); break; }
            offset += n;
            remaining -= n;
        }
        bytes_read = offset;

        printf("Handshake raw bytes (%d):\n", bytes_read);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Handshake raw bytes (%d):", bytes_read);
        for (int j = 0; j < bytes_read; j++) printf("%02X ", response[j]);
        printf("\n");
        log_hex_bytes(LOG_SOURCE_SW, LOG_LEVEL_INFO, response, bytes_read);

        /* Validate total packet length */
        uint32_t response_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];
        if (bytes_read != (int)(2 + 4 + response_length)) {
            printf("Packet size is not expected length\n");
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Packet size is not expected length - Handshake Failed");
            sp_close(port);
            continue;
        }

        /* Validate CRC */
        if (bytes_read >= 8) {
            uint16_t received_crc = (response[bytes_read - 2] << 8) | response[bytes_read - 1];
            uint16_t computed_crc = CRC_crc16_ccitt(response, bytes_read - 2);
            if (received_crc != computed_crc) {
                printf("Handshake CRC failed — expected %04X, got %04X\n",
                       computed_crc, received_crc);
                log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Handshake CRC failed");
                sp_close(port);
                continue;
            }
            printf("Valid handshake CRC\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Valid handshake CRC");
        }

        /* Check response header matches expected ACK */
        if (bytes_read >= 2) {
            unsigned short response_header = (response[0] << 8) | response[1];
            if (response_header == expected_ack) {
                log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Device found on port: %s", port_name);
                printf("Device found on %s\n", port_name);
                strncpy(out_port_name, port_name, max_len - 1);
                out_port_name[max_len - 1] = '\0';
                sp_close(port);
                sp_free_port_list(port_list);
                return 1;
            }
        }

        sp_close(port);
    }

    sp_free_port_list(port_list);
    return 0;
}

/**
 * Opens `port_name`, sends a packet with `header` and optional `payload`,
 * reads and validates the response, and returns the JSON payload as a
 * heap-allocated string. Returns an error JSON string
 * on failure.
 *
 * Never returns NULL
 *
 * Retries up to MAX_RETRIES times on CRC mismatch, short reads, or write
 * failures, reopening the port from scratch if a flush fails.
 *
 * Packet format:
 *   [2B header][4B length = payload_len + 2][payload bytes][2B CRC-16/CCITT]
 */
/** ======================================================================
 * Persistent command port
 *
 * Opening + configuring the COM port costs ~195 ms on Windows, and the old
 * write_to_port() paid that on EVERY command. The command port is now opened
 * once, kept in cmd_port, and reused until a failure (or a re-scan) closes it.
 *
 * Paste this whole block in place of the old write_to_port(), and make two
 * small edits elsewhere:
 *
 *   1. Forward Declaration region, add:
 *          void cmd_port_close(void);
 *
 *   2. Top of find_com_port(), add:
 *          if (skip_port == NULL) cmd_port_close();
 *      (a command-port re-scan must not collide with our own open handle;
 *       the stream-port scan passes skip_port, so it leaves the handle alone)
 *
 * Requires now_ms() (QueryPerformanceCounter helper) defined above this block.
 * ====================================================================== */

/** Serializes command-port use so two callers can never interleave a request
 * and response. CRITICAL_SECTION is re-entrant for the same thread. */
static CRITICAL_SECTION cmd_lock;
static INIT_ONCE        cmd_lock_init_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK cmd_lock_init_callback(PINIT_ONCE init_once, PVOID param, PVOID* context) {
    InitializeCriticalSection(&cmd_lock);
    return TRUE;
}

static void ensure_cmd_lock_ready(void) {
    InitOnceExecuteOnce(&cmd_lock_init_once, cmd_lock_init_callback, NULL, NULL);
}

static struct sp_port* cmd_port         = NULL;  /* open handle, NULL when closed */
static char            cmd_port_name[64] = {0};  /* name cmd_port was opened with */

/* Closes and forgets the persistent handle. Caller must hold cmd_lock. */
static void cmd_port_close_locked(void) {
    if (cmd_port) {
        sp_close(cmd_port);
        sp_free_port(cmd_port);
        cmd_port = NULL;
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Command port closed (%s)", cmd_port_name);
    }
    cmd_port_name[0] = '\0';
}

/* Thread-safe close. Call before re-scanning for the command port, or on shutdown. */
void cmd_port_close(void) {
    ensure_cmd_lock_ready();
    EnterCriticalSection(&cmd_lock);
    cmd_port_close_locked();
    LeaveCriticalSection(&cmd_lock);
}

/* Long-running commands get a longer wait for the first reply bytes. */
static int response_timeout_ms(unsigned short header) {
    return header == FW_TEST_COMMAND ? FW_TEST_TIMEOUT_MS : DEFAULT_RESPONSE_TIMEOUT_MS;
}

/* The test command must NOT be resent: a retry would re-trigger the whole
  test run. Every other command keeps MAX_RETRIES. 
 */
static int max_attempts_for(unsigned short header) {
    return header == FW_TEST_COMMAND ? 1 : MAX_RETRIES;
}

static char* write_to_port_impl(const char* port_name, unsigned short header,
                                const unsigned char* payload, int payload_length) {

    struct sp_port* port;
    char* json_string_heap = NULL;
    unsigned char response[4096];
    int bytes_read = 0;
    int success    = 0;
    int reused     = 0;

    /** Phase timestamps (ms). Per-attempt ones are overwritten on each retry,
     * so they describe the last (successful) attempt; total includes retries. */
    double t0 = 0, t_open = 0, t_w0 = 0, t_w1 = 0;
    double t_r1 = 0, t_r2 = 0, t_r3 = 0;

    t0 = now_ms();

    /** Reuse the already-open command port when possible. Opening + configuring
     * only happens on first use, for a different port name, or after a failure
     * closed the handle. */
    if (cmd_port && strcmp(cmd_port_name, port_name) == 0) {
        port = cmd_port;
        reused = 1;
    } else {
        cmd_port_close_locked();

        if (sp_get_port_by_name(port_name, &port) != SP_OK) {
            printf("Failed to get port name\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Failed to find to COM port ");
            return strdup(NO_COM_PORT);
        }
        if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
            printf("Failed to open port\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Failed to open to COM port ");
            sp_free_port(port);
            return strdup(NO_COM_PORT);
        }

        sp_flush(port, SP_BUF_INPUT);
        sp_flush(port, SP_BUF_OUTPUT);
        check(sp_set_baudrate(port, BAUD_RATE));
        check(sp_set_bits(port, DATA_BITS));
        check(sp_set_parity(port, SP_PARITY_NONE));
        check(sp_set_stopbits(port, STOP_BITS));

        /* Keep it open for the next call */
        cmd_port = port;
        strncpy(cmd_port_name, port_name, sizeof(cmd_port_name) - 1);
        cmd_port_name[sizeof(cmd_port_name) - 1] = '\0';
    }

    t_open = now_ms();
    for (int attempt = 0; attempt < max_attempts_for(header); attempt++) {
        printf("Attempt %d...\n", attempt + 1);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Attempt %d...\n", attempt + 1);

        memset(response, 0, sizeof(response));
        bytes_read = 0;

        /* If flushing fails the port may be in a bad state so we reopen it */
        if (sp_flush(port, SP_BUF_BOTH) != SP_OK) {
            printf("Flush failed on attempt %d — reopening port\n", attempt + 1);
            log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Flush failed on attempt %d — reopening port\n", attempt + 1);
            sp_close(port);
            sp_free_port(port);
            cmd_port = NULL;              /* the cached handle is gone */
            cmd_port_name[0] = '\0';
            if (sp_get_port_by_name(port_name, &port) != SP_OK){
                log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Reconnection to port failed");
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            }
            if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
                sp_free_port(port);
                log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Reconnection to port failed");
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            }
            check(sp_set_baudrate(port, BAUD_RATE));
            check(sp_set_bits(port, DATA_BITS));
            check(sp_set_parity(port, SP_PARITY_NONE));
            check(sp_set_stopbits(port, STOP_BITS));

            cmd_port = port;              /* cache the reopened handle */
            strncpy(cmd_port_name, port_name, sizeof(cmd_port_name) - 1);
            cmd_port_name[sizeof(cmd_port_name) - 1] = '\0';
        }

        /* Build outbound packet */
        unsigned char packet[4096];
        int index = 0;

        packet[index++] = (header >> 8) & 0xFF;
        packet[index++] =  header        & 0xFF;

        uint32_t length = (uint32_t)(payload_length + 2);  /* +2 for CRC */
        packet[index++] = (length >> 24) & 0xFF;
        packet[index++] = (length >> 16) & 0xFF;
        packet[index++] = (length >>  8) & 0xFF;
        packet[index++] =  length         & 0xFF;

        if (payload && payload_length > 0) {
            memcpy(&packet[index], payload, payload_length);
            index += payload_length;
        }

        uint16_t crc = CRC_crc16_ccitt(packet, index);
        packet[index++] = (crc >> 8) & 0xFF;
        packet[index++] =  crc        & 0xFF;

        t_w0 = now_ms();

        int bytes_written = sp_blocking_write(port, packet, index, 1000);

        t_w1 = now_ms();

        if (header == FW_TEST_COMMAND){
            log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Firmware tests started - waiting up to %d ms", FW_TEST_TIMEOUT_MS);
        }

        printf("bytes_written=%d index=%d\n", bytes_written, index);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "bytes_written=%d index=%d", bytes_written, index);

        if (bytes_written < 0) {
            char* err = sp_last_error_message();
            printf("Write error: %s\n", err);
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Write Error: %s", err);
            sp_free_error_message(err);
            continue;
        }
        if (bytes_written != index) { printf("Short write — retrying\n"); log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Fewer bytes than requested — retrying"); continue; }

        t_r1 = now_ms();

        /* Read fixed 6-byte prefix (header + length) */
        bytes_read = sp_blocking_read(port, response, 6, response_timeout_ms(header));
        if (bytes_read != 6) {
            printf("Failed to read header/length (got %d, waiting=%d) — retrying\n",
                   bytes_read, sp_input_waiting(port));

            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Failed to read header/length (got %d, waiting=%d) — retrying\n",
                   bytes_read, sp_input_waiting(port));
            continue;
        }

        t_r2 = now_ms();

        /* Read remaining payload + CRC bytes */
        uint32_t payload_crc_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];

        int remaining = payload_crc_length;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, response + offset, remaining, 1000);
            if (n <= 0) { printf("Failed to read remaining bytes\n"); log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Failed to read remaining bytes"); break; }
            offset    += n;
            remaining -= n;
        }
        bytes_read = offset;

        t_r3 = now_ms();

        printf("Raw bytes received (%d):\n", bytes_read);
        // log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Raw bytes received (%d):\n", bytes_read);
        log_event(LOG_SOURCE_FW, LOG_LEVEL_INFO, "Raw bytes received (%d):", bytes_read);
        for (int i = 0; i < bytes_read; i++) printf("%02X ", response[i]);
        printf("\n");
        log_hex_bytes(LOG_SOURCE_SW, LOG_LEVEL_INFO, response, bytes_read);

        if (bytes_read < 8) { printf("Packet too small — retrying\n"); log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Packet too small — retrying"); continue; }

        /* Validate total length */
        uint32_t response_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];
        if (bytes_read != (int)(2 + 4 + response_length)) {
            printf("Packet size mismatch — retrying\n");
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "Packet size mismatch — retrying");
            continue;
        }

        /* Validate CRC */
        uint16_t received_crc = (response[bytes_read - 2] << 8) | response[bytes_read - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(response, bytes_read - 2);
        if (received_crc != computed_crc) {
            printf("CRC mismatch — retrying (%04X vs %04X)\n", computed_crc, received_crc);
            log_event(LOG_SOURCE_FW, LOG_LEVEL_INFO, "CRC mismatch — retrying (%04X vs %04X)\n", computed_crc, received_crc);
            continue;
        }

        unsigned short response_header = (response[0] << 8) | response[1];

        /* Firmware signals it received our packet with a bad CRC */
        if (response_header == FW_CRC_ERROR) {
            printf("FW CRC error — retrying\n");
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "FW received packet with bad CRC — retrying");
            continue;
        }

        /* Valid response headers start with 0x5 */
        if ((response_header & 0xF000) != 0x5000) {
            printf("Unexpected response header — retrying\n");
            log_event(LOG_SOURCE_FW, LOG_LEVEL_INFO, "Unexpected response header (should start with 0x5) — retrying");
            continue;
        }

        printf("Valid response received\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Valid response received");
        success = 1;
        break;
    }

    if (!success) {
        printf("All retries failed\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "All retries failed. Closing connection to port");
        /* Drop the persistent handle so the next call (or re-scan) starts clean */
        cmd_port_close_locked();
        return strdup("{ \"ERROR\": \"Communication failed\" }");
    }

    /* Extract the JSON payload that sits between the 6-byte header and 2-byte CRC */
    if (bytes_read > 8) {
        int json_length = bytes_read - 8;
        json_string_heap = (char*)malloc(json_length + 1);
        if (!json_string_heap) {
            cmd_port_close_locked();
            return NULL;
        }
        memcpy(json_string_heap, &response[6], json_length);
        json_string_heap[json_length] = '\0';
        printf("JSON Response:\n%s\n", json_string_heap);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "JSON Response:\n%s\n", json_string_heap);
    }

    /** The port stays open on success - nothing to close or free here.
     *
     * Per-phase timing for the successful attempt:
     *   port            = "opened" (paid the open+config cost) or "reused"
     *   open+config     = get port, open, flush, baud/bits/parity/stop (0 when reused)
     *   write           = sp_blocking_write
     *   wait_first_byte = write finished -> first 6 bytes of reply arrived (firmware + USB latency)
     *   read_rest       = remaining payload + CRC bytes
     *   total           = whole function, including any retries */
    double t_end = now_ms();
    log_event(LOG_SOURCE_SW, LOG_LEVEL_TIMING,
        "Timing: port=%s open+config=%.1f write=%.1f wait_first_byte=%.1f read_rest=%.1f total=%.1f ms",
        reused ? "reused" : "opened",
        t_open - t0, t_w1 - t_w0, t_r2 - t_r1, t_r3 - t_r2, t_end - t0);

    return json_string_heap;
}

/**
 * Now serialized and using the
 * persistent command port. Never returns NULL except on allocation failure
 * or an empty firmware reply body (unchanged from the old version).
 */
char* write_to_port(const char* port_name, unsigned short header,
                    const unsigned char* payload, int payload_length) {
    ensure_cmd_lock_ready();
    EnterCriticalSection(&cmd_lock);
    char* result = write_to_port_impl(port_name, header, payload, payload_length);
    LeaveCriticalSection(&cmd_lock);
    return result;
}
/**
 * Windows thread entry point for the stream reader.
 *
 * This thread owns the stream port for its entire lifetime. It:
 *   1. Opens and configures the stream port.
 *   2. Reads the start-streaming ACK packet and pushes it to the queue.
 *   3. Enters a read loop, parsing and CRC-validating each incoming data packet
 *      and pushing the JSON payload to the stream queue for JS consumption.
 *   4. Exits cleanly when it receives a 0x5501 stop ACK or stream_running is cleared.
 *
 * The stream port handle is stored in stream_port_handle under stream_port_mutex
 * so that startStreaming() can detect when the thread is ready.
 */
DWORD WINAPI stream_thread(LPVOID arg) {
    struct sp_port* port;

    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("Failed to get stream port\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to get stream port");
        return 1;
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("Failed to open stream port\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to open stream port");
        return 1;
    }

    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    /* Publish the open port handle so startStreaming() can detect readiness */
    WaitForSingleObject(stream_port_mutex, INFINITE);
    stream_port_handle = port;
    ReleaseMutex(stream_port_mutex);

        /* Read start streaming ACK */
    unsigned char ack_buf[2048];                          

    int ack_read = sp_blocking_read(port, ack_buf, 6, 5000);   
    if (ack_read != 6) {
        printf("[STREAM] Failed to read start ack header\n");
        log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[Stream] Failed to read start ack header");
        sp_close(port); sp_free_port(port);
        return 1;
    }

    uint32_t ack_payload_len =
        ((uint32_t)ack_buf[2] << 24) | ((uint32_t)ack_buf[3] << 16) |
        ((uint32_t)ack_buf[4] <<  8) |  (uint32_t)ack_buf[5];

    /* reject lengths that would overflow ack_buf */
    if (ack_payload_len < 2 || ack_payload_len > sizeof(ack_buf) - 6) {
        printf("[STREAM] Invalid ack payload length: %u\n", ack_payload_len);
        log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[Stream] Invalid ack payload length: %u", ack_payload_len);
        sp_close(port); sp_free_port(port);
        return 1;
    }

    int ack_remaining = (int)ack_payload_len;
    int ack_offset    = 6;
    while (ack_remaining > 0) {
        int n = sp_blocking_read(port, ack_buf + ack_offset, ack_remaining, 1000);
        if (n <= 0) break;
        ack_offset    += n;
        ack_remaining -= n;
    }

    unsigned short ack_header = (ack_buf[0] << 8) | ack_buf[1];
    if ((ack_header & 0xF000) != 0x2000) {
        printf("[STREAM] Unexpected ack header: %02X\n", ack_header);
        log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[Stream] Unexpected ack header");
        sp_close(port); sp_free_port(port);
        return 1;
    }

    int ack_json_len = ack_offset - 8;
    if (ack_json_len > 0) {
        char ack_json[2048];
        if (ack_json_len > (int)sizeof(ack_json) - 1)
            ack_json_len = sizeof(ack_json) - 1;
        memcpy(ack_json, &ack_buf[6], ack_json_len);
        ack_json[ack_json_len] = '\0';
        printf("[STREAM] Start ack: %s\n", ack_json);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "[STREAM] Start ack: %s", ack_json);
        stream_queue_push(ack_json, stream_block_on_full);

        /* an empty log dump sends only the end packet, so stop here */
        if (strstr(ack_json, "\"done\"")) {
            stream_in_loop = 1;          /* let startStreaming() return */
            goto stream_cleanup;
        }
    }

    /* Signal startStreaming() that the thread is ready to receive data */
    stream_in_loop = 1;

    /* Main data loop: read packets until stopped */
    unsigned char buffer[2048];

    /* Throttle state for logging stream packets (see STREAM_LOG_INTERVAL_MS) */
    ULONGLONG last_stream_log_ms = 0;
    int       stream_logged_once = 0;

    while (stream_running) {

        int header_read = sp_blocking_read(port, buffer, 6, 500);
        if (header_read < 0)  {
            log_event(LOG_SOURCE_FW, LOG_LEVEL_ERROR, "[Stream] Read error");
            printf("[STREAM] Read error\n");
            sp_flush(port, SP_BUF_INPUT);
            break;
        }
        if (header_read == 0) continue;
        if (header_read != 6) {
            log_event(LOG_SOURCE_FW, LOG_LEVEL_ERROR, "[STREAM] Partial header: %d bytes\n", header_read);
            printf("[STREAM] Partial header: %d bytes\n", header_read);
            continue;
        }

        unsigned short data_header = (buffer[0] << 8) | buffer[1];

        /* Firmware sends 0x5501 to acknowledge the stop command */
        if (data_header == 0x5501) {
            printf("[STREAM] Stop ack received (0x5501)\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "[STREAM] Stop ack received (0x5501)");
            break;
        }

        /* All valid stream data headers start with 0x2 */
        if ((data_header & 0xF000) != 0x2000) {
            printf("[STREAM] Unexpected data header: %02X\n", data_header);
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[STREAM] Unexpected data header: %02X", data_header);
            continue;
        }

        uint32_t payload_crc_len =
            ((uint32_t)buffer[2] << 24) | ((uint32_t)buffer[3] << 16) |
            ((uint32_t)buffer[4] <<  8) |  (uint32_t)buffer[5];

        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6) {
            printf("[STREAM] Invalid payload length: %u\n", payload_crc_len);
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[STREAM] Invalid payload length: %u", payload_crc_len);
            continue;
        }

        int remaining = (int)payload_crc_len;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 500);
            if (n <= 0) break;
            offset    += n;
            remaining -= n;
        }
        int total_bytes = offset;

        /* Validate CRC before queuing */
        uint16_t received_crc = (buffer[total_bytes - 2] << 8) | buffer[total_bytes - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, total_bytes - 2);
        if (received_crc != computed_crc) {
            printf("[STREAM] CRC mismatch — received: %04X computed: %04X\n",
                   received_crc, computed_crc);
            log_event(LOG_SOURCE_FW, LOG_LEVEL_WARNING, "[STREAM] CRC mismatch — received: %04X computed: %04X",
                   received_crc, computed_crc);
            continue;
        }

        int json_len = total_bytes - 8;
        if (json_len > 0) {
            char json_buf[2048];
            memcpy(json_buf, &buffer[6], json_len);
            json_buf[json_len] = '\0';
            printf("%s\n", json_buf);
            ULONGLONG now_ms = GetTickCount64();
            if (!stream_logged_once || now_ms - last_stream_log_ms >= STREAM_LOG_INTERVAL_MS) {
                log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "[STREAM] Sample packet: %s", json_buf);
                last_stream_log_ms = now_ms;
                stream_logged_once = 1;
            }
            stream_queue_push(json_buf, stream_block_on_full);

            /* flight log dump finished */
            if (strstr(json_buf, "\"done\"")) break;
        }
    }

stream_cleanup:
    /* Clear shared handle before closing so callers can detect shutdown */
    WaitForSingleObject(stream_port_mutex, INFINITE);
    stream_port_handle = NULL;
    ReleaseMutex(stream_port_mutex);

    sp_close(port);
    sp_free_port(port);
    return 0;
}

#pragma endregion


#pragma region Wrapped And Called From JS

/**
 * Pushes a heap copy of `json` onto the circular stream queue.
 * block = 0: drop the packet if the queue is full (quaternion / receiver streams).
 * block = 1: wait for room instead (flight log dump, where every packet matters).
 */
void stream_queue_push(const char* json, int block) {
    for (;;) {
        WaitForSingleObject(stream_queue_mutex, INFINITE);
        int next_head = (stream_queue_head + 1) % STREAM_QUEUE_SIZE;
        if (next_head != stream_queue_tail) {
            stream_queue[stream_queue_head] = strdup(json);
            stream_queue_head = next_head;
            ReleaseMutex(stream_queue_mutex);
            return;
        }
        ReleaseMutex(stream_queue_mutex);

        if (!block || !stream_running) return;   /* old behavior: drop */
        Sleep(2);
    }
}

/**
 * Dequeues and returns the oldest packet from the stream queue, or NULL if empty.
 * The caller is responsible for freeing the returned string.
 */
char* getNextStreamPacket() {
    WaitForSingleObject(stream_queue_mutex, INFINITE);
    if (stream_queue_head == stream_queue_tail) {
        ReleaseMutex(stream_queue_mutex);
        return NULL;
    }
    char* json = stream_queue[stream_queue_tail];
    stream_queue_tail = (stream_queue_tail + 1) % STREAM_QUEUE_SIZE;
    ReleaseMutex(stream_queue_mutex);
    return json;
}

/**
 * Starts streaming quaternion data from the drone.
 *
 * 1. Verifies the command port (verified_port) via handshake if not already done.
 * 2. Verifies the stream port (stream_port) via a separate handshake, skipping
 *    the already-claimed command port.
 * 3. Sends the start-streaming command via the command port.
 * 4. Creates the stream thread and blocks until it signals it has entered the
 *    data loop, ensuring the first packet can be dequeued immediately after return.
 *
 * Returns 1 on success, 0 on failure.
 */
int startStreaming(const char* command) {
    unsigned short header = map_command(command);
    if (header == 0xFFFF)  {
        printf("Invalid header in startStreaming\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Invalid header in startStreaming(): %s", command);
        return 0;
    }
    if (stream_running)    { printf("Stream already running\n"); log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Stream already running");           return 1; }

    stream_header = header;

    stream_block_on_full = (header == 0x8504);
    stream_stop_header = (header == 0x8504) ? 0x8505 :
                        (header == 0x8502) ? 0x8503 :
                        (header == 0x8506) ? 0x8507 : STREAM_STOP_COMMAND;

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Command port verification failed in startStreaming\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Command port verification failed in startStreaming()");
            return 0;
        }
        port_verified = 1;
        printf("Command port verified: %s\n", verified_port);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Command port verified: %s", verified_port);
    }

    if (!stream_port_verified) {
        if (!find_com_port(0x4000, 0x2000, stream_port, sizeof(stream_port), verified_port)) {
            printf("Stream port verification failed in startStreaming\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Stream port verification failed in startStreaming()");
            return 0;
        }
        stream_port_verified = 1;
        printf("Stream port verified: %s\n", stream_port);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Stream port verified: %s", stream_port);
    }

    // char* result = write_to_port(verified_port, header, NULL, 0);
    // if (is_error_result(result)) {
    //     printf("Failed to send start streaming command\n");
    //     log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to send start-streaming command");
    //     free(result);
    //     return 0;
    // }
    // free(result);

    stream_port_mutex  = CreateMutex(NULL, FALSE, NULL);
    stream_queue_mutex = CreateMutex(NULL, FALSE, NULL);
    if (!stream_port_mutex) {
        printf("Failed to create mutex\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to create stream_port_mutex in startStreaming()");
        return 0;
    }

    /* discard anything left over from a previous stream */
    while (stream_queue_tail != stream_queue_head) {
        free(stream_queue[stream_queue_tail]);
        stream_queue_tail = (stream_queue_tail + 1) % STREAM_QUEUE_SIZE;
    }

    /* 1. Start the thread FIRST so the stream port is open before the firmware sends anything */
    stream_port_handle = NULL;
    stream_running = 1;
    stream_in_loop = 0;
    stream_thread_handle = CreateThread(NULL, 0, stream_thread, NULL, 0, NULL);
    if (!stream_thread_handle) {
        printf("Failed to create stream thread\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to create stream thread in startStreaming()");
        stream_running = 0;
        return 0;
    }

    /* 2. Wait until the thread has opened the port (it then blocks reading the first packet) */
    for (int waited = 0; ; waited += 10) {
        WaitForSingleObject(stream_port_mutex, INFINITE);
        struct sp_port* h = stream_port_handle;
        ReleaseMutex(stream_port_mutex);
        if (h != NULL) break;

        if (waited > 3000 || WaitForSingleObject(stream_thread_handle, 0) == WAIT_OBJECT_0) {
            stream_running = 0;
            WaitForSingleObject(stream_thread_handle, 6000);
            CloseHandle(stream_thread_handle);
            stream_thread_handle = NULL;
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Stream port did not open in startStreaming()");
            return 0;
        }
        Sleep(10);
    }

    /* 3. NOW tell the firmware to start sending */
    char* result = write_to_port(verified_port, header, NULL, 0);
    if (is_error_result(result)) {
        printf("Failed to send start streaming command\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Failed to send start-streaming command");
        free(result);
        stream_running = 0;
        WaitForSingleObject(stream_thread_handle, 6000);   /* thread exits after its read times out */
        CloseHandle(stream_thread_handle);
        stream_thread_handle = NULL;
        return 0;
    }
    free(result);

    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Streaming started (%s)", command);

    /* 4. Wait for the thread to receive the first packet and enter its loop */
    while (1) {
        if (stream_in_loop) break;

        if (WaitForSingleObject(stream_thread_handle, 0) == WAIT_OBJECT_0) {
            CloseHandle(stream_thread_handle);
            stream_thread_handle = NULL;
            stream_running = 0;
            return 0;
        }
        Sleep(10);
    }

    return 1;
}

/**
 * Stops streaming and cleans up all streaming resources.
 *
 * Sends the stop command via the command port (the stream thread reads the
 * resulting 0x5501 ACK from the stream port and exits its loop). Then waits
 * for the thread to fully exit before releasing handles.
 *
 * Returns 1 on success (including the case where streaming wasn't running).
 */
int stopStreaming() {
    if (!stream_running) { printf("Stream is not running\n"); log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Stream is not running"); return 1; }


    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Sending stop command 0x%04X", stream_stop_header);
    
    char* result = write_to_port(verified_port, stream_stop_header, NULL, 0);
    if (is_error_result(result)) {
        printf("Warning: Failed to send stop streaming command\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_WARNING, "Failed to send stop-streaming command");
    }
    if (result) free(result);

    stream_running = 0;
    stream_in_loop = 0;

    WaitForSingleObject(stream_thread_handle, INFINITE);
    CloseHandle(stream_thread_handle);
    stream_thread_handle = NULL;

    CloseHandle(stream_port_mutex);
    stream_port_mutex = NULL;

    CloseHandle(stream_queue_mutex);
    stream_queue_mutex = NULL;

    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Streaming stopped");

    return 1;
}
/**
 * Fetches all current values for the given page from the hardware and returns
 * them as a heap-allocated JSON string (caller must free).
 *
 * Verifies the command port on first call (or after a comm failure). Resets
 * port_verified on failure so the next call will re-scan for the device.
 */
char* populateAll(const char* command) {
    unsigned short header = map_command(command);
    if (header == 0xFFFF) {
        printf("Invalid header in populateAll()\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Invalid header in populateAll(): %s", command);
        return strdup(NO_COM_PORT);
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Port verification failed inside populateAll()\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Port verification failed in populateAll()");
            return strdup(NO_COM_PORT);
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Command port verified: %s", verified_port);
    }

    char* result = write_to_port(verified_port, header, NULL, 0);
    if (is_error_result(result)) {
        printf("Communication failed — resetting port verification\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Communication failed in populateAll(%s) — resetting port", command);
        port_verified = 0;
        verified_port[0] = '\0';
        if (result == NULL) return strdup(NO_COM_PORT);
    }

    return result;
}

/**
 * Sends a single updated setting to the hardware and returns the firmware's
 * response as a heap-allocated JSON string (caller must free).
 *
 * Verifies the command port on first call (or after a comm failure). Resets
 * port_verified on failure so the next call will re-scan for the device.
 */
char* updateValue(const char* command, const char* payload) {
    unsigned short header = map_command(command);
    if (header == 0xFFFF) {
        printf("Invalid header in updateValue()\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Invalid header in updateValue(): %s", command);
        return strdup(NO_COM_PORT);
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Port verification failed inside updateValue()\n");
            log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Port verification failed in updateValue()");
            return strdup(NO_COM_PORT);
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
        log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Command port verified: %s", verified_port);
    }

    char* result = write_to_port(verified_port, header,
                                 (const unsigned char*)payload, strlen(payload));
    if (is_error_result(result)) {
        printf("Communication failed — resetting port verification\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Communication failed in updateValue(%s) — resetting port", command);
        port_verified = 0;
        verified_port[0] = '\0';
        if (result == NULL) return strdup(NO_COM_PORT);
    }

    return result;
}

#pragma endregion

#pragma region Log Queue

#define LOG_QUEUE_SIZE 128

static char*        log_queue[LOG_QUEUE_SIZE];
static volatile int  log_queue_head = 0;   /* write index */
static volatile int  log_queue_tail = 0;   /* read index  */
static HANDLE        log_queue_mutex = NULL;
//static volatile int  log_queue_ready = 0;  /* one-time init guard */
static INIT_ONCE log_queue_init_once = INIT_ONCE_STATIC_INIT;

static BOOL CALLBACK log_queue_init_callback(PINIT_ONCE init_once, PVOID param, PVOID* context){
    log_queue_mutex = CreateMutex(NULL, FALSE, NULL);
    return TRUE;
}

static const char* log_source_name(LogSource source) {
    return source == LOG_SOURCE_FW ? "FW" : "SW";
}

static const char* log_level_name(LogLevel level) {
    switch (level) {
        case LOG_LEVEL_WARNING: return "WARNING";
        case LOG_LEVEL_ERROR:   return "ERROR";
        case LOG_LEVEL_TIMING:    return "TIMING";
        default:                return "INFO";
    }
}

/** Guarantees log_queue_mutex is created exactly once, no matter how many
 * threads call this concurrently (see the comment above log_queue_init_once).
 * Logging can happen before any streaming has started, so this can't rely
 * on being called from a single known thread.
 */
static void ensure_log_queue_ready(void) {
    InitOnceExecuteOnce(&log_queue_init_once, log_queue_init_callback, NULL, NULL);
}

/** Escapes '"', '\\', and every C0 control character (0x00-0x1F, which
 * includes '\n', '\r', '\t', etc.) so `message` is safe to embed as a JSON
 * string value. Raw control bytes anywhere in the message — including ones
 * that arrive via a %s argument, such as the trailing \r\n that Windows'
 * FormatMessage() appends to sp_last_error_message() — would otherwise
 * produce invalid JSON that JSON.parse rejects with "Bad control character
 * in string literal". `out` should be roughly 2x the expected message
 * length (worst case 6x, if every byte were a control character).
 */
static void json_escape(const char* message, char* out, size_t out_size) {
    size_t j = 0;
    for (size_t i = 0; message[i] != '\0'; i++) {
        unsigned char c = (unsigned char)message[i];
 
        if (c == '"' || c == '\\') {
            if (j + 2 >= out_size) break;
            out[j++] = '\\'; out[j++] = (char)c;
        } else if (c == '\n') {
            if (j + 2 >= out_size) break;
            out[j++] = '\\'; out[j++] = 'n';
        } else if (c == '\r') {
            if (j + 2 >= out_size) break;
            out[j++] = '\\'; out[j++] = 'r';
        } else if (c == '\t') {
            if (j + 2 >= out_size) break;
            out[j++] = '\\'; out[j++] = 't';
        } else if (c < 0x20) {
            /* Any other control character: \u00XX escape */
            if (j + 6 >= out_size) break;
            j += snprintf(out + j, out_size - j, "\\u%04x", c);
        } else {
            if (j + 1 >= out_size) break;
            out[j++] = (char)c;
        }
    }
    out[j] = '\0';
}

/**
 * Pushes a heap copy of `json` onto the circular log queue. Thread-safe —
 * uses log_queue_mutex only, so it never contends with stream_queue_mutex.
 * If the queue is full, the OLDEST entry is dropped to make room, so a
 * slow-draining UI still shows the most recent errors.
 */
void log_queue_push(const char* json) {
    ensure_log_queue_ready();
    WaitForSingleObject(log_queue_mutex, INFINITE);
    int next_head = (log_queue_head + 1) % LOG_QUEUE_SIZE;
    if (next_head == log_queue_tail) {
        free(log_queue[log_queue_tail]);
        log_queue_tail = (log_queue_tail + 1) % LOG_QUEUE_SIZE;
    }
    log_queue[log_queue_head] = strdup(json);
    log_queue_head = next_head;
    ReleaseMutex(log_queue_mutex);
}

/**
 * Dequeues and returns the oldest log entry, or NULL if empty.
 * Caller must free the returned string.
 */
char* getNextLogPacket() {
    ensure_log_queue_ready();
    WaitForSingleObject(log_queue_mutex, INFINITE);
    if (log_queue_head == log_queue_tail) {
        ReleaseMutex(log_queue_mutex);
        return NULL;
    }
    char* json = log_queue[log_queue_tail];
    log_queue_tail = (log_queue_tail + 1) % LOG_QUEUE_SIZE;
    ReleaseMutex(log_queue_mutex);
    return json;
}

/**
 * Builds a JSON log entry ({source, level, timestamp, message}) and pushes
 * it to the log queue. Safe to call from any thread — the command-port
 * calls, the stream thread, wherever. Also still printf's for local
 * console debugging.
 */
void log_event(LogSource source, LogLevel level, const char* format, ...) {
    char message[512];
    va_list args;
    va_start(args, format);
    vsnprintf(message, sizeof(message), format, args);
    va_end(args);

    char escaped[1024];
    json_escape(message, escaped, sizeof(escaped));

    SYSTEMTIME st;
    GetLocalTime(&st);

    char json[1200];
    snprintf(json, sizeof(json),
        "{\"source\": \"%s\", \"level\": \"%s\", \"timestamp\": \"%04d-%02d-%02d %02d:%02d:%02d\", \"message\": \"%s\"}",
        log_source_name(source), log_level_name(level),
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond,
        escaped);

    printf("[%s][%s] %s\n", log_source_name(source), log_level_name(level), message);
    log_queue_push(json);
}

#pragma endregion

#pragma region Main Testing

int main() {
    printf("---- OSCAR USB Backend Tests ----\n\n");
    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "---- OSCAR USB Backend Tests ----");

    printf("Searching for device...\n");
    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Searching for device...");
    if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
        printf("Device not found.\n");
        log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "Device not found.");
        return 1;
    }
    port_verified = 1;
    printf("Verified device on port: %s\n\n", verified_port);
    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Verified device on port: %s", verified_port);

    // /* TEST populateAll() */
    // printf("Testing populateAll(\"GetMotorPage\")...\n");
    // char* populate_response = populateAll("GetMotorPage");
    // if (!populate_response) { printf("populateAll failed.\n"); }
    // else { printf("populateAll Success:\n%s\n\n", populate_response); free(populate_response); }

    // /* TEST updateValue() */
    // printf("Testing updateValue(\"SetMotorControlDisable\", \"0\")...\n");
    // char* update_response = updateValue("SetMotorControlDisable", "0");
    // if (!update_response) { printf("updateValue failed.\n"); }
    // else { printf("updateValue Success:\n%s\n\n", update_response); free(update_response); }

    /* TEST streaming */
    startStreaming("StartStreamingQuaternionData");

    printf("Testing populateAll(\"GetInitialValuesVolt\")...\n");
    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "Testing populateAll(\"GetInitialValuesVolt\")...");
    char* populate_response = populateAll("GetInitialValuesVolt");
    if (!populate_response) { printf("populateAll failed.\n"); log_event(LOG_SOURCE_SW, LOG_LEVEL_ERROR, "populateAll failed."); }
    else { printf("populateAll Success:\n%s\n\n", populate_response); log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "populateAll Success:\n%s", populate_response); free(populate_response); }

    Sleep(2000);  /* Let it stream for 2 seconds */
    stopStreaming();

    printf("---- Test Complete ----\n");
    log_event(LOG_SOURCE_SW, LOG_LEVEL_INFO, "---- Test Complete ----");
    return 0;
}

#pragma endregion