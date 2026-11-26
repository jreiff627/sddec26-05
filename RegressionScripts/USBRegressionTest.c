/*
 * USBRegressionTest.c - Automated regression test harness for OSCAR's USB backend
 *
 * This is a standalone test runner built from the port-handling code in
 * USBCommunication.c (find_com_port / write_to_port / map_command / CRC
 * helpers, copied verbatim). Instead of the interactive Electron frontend
 * driving individual calls, this program walks a fixed table of test cases,
 * sends each one over the verified command port, and uses the SAME response
 * validation that write_to_port already does (packet-length check, CRC-16
 * check, FW_CRC_ERROR check, response-header-family check) to decide pass/fail.
 *
 * Output:
 *   - Console: [PASS]/[FAIL]/[SKIP] per test, then "X / Y tests passed".
 *   - Log file: regression_log_<timestamp>.txt, containing only the tests
 *     that failed, with the command, header, and the reason (the error JSON
 *     returned by write_to_port).
 *
 * SAFETY: Some commands actually move the motors or overwrite calibration
 * data. Those are gated behind an interactive y/n confirmation at startup so
 * a routine regression run can't spin motors or wipe calibration by accident.
 *
 * QUATERNION STREAMING: this is tested separately from every other command
 * (see run_quat_streaming_test()), because the stream port does not answer its
 * handshake until AFTER the device has received StartStreamingQuaternionData
 * over the command port — it can't be located up front the way every other
 * test's target port can. The streaming test also reads and CRC-validates a
 * few real data packets rather than just checking the command-port ACK.
 *
 * To compile standalone:
 *   gcc -o USBRegressionTest.exe USBRegressionTest.c -lserialport -lsetupapi
 *
 * Run it with props off / motor disconnected the first few times until
 * you're confident about which tests are safe to leave enabled.
 */

#include <libserialport.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>

#include <windows.h>

/* Serial port configuration - must match USBCommunication.c */
#define BAUD_RATE       115200
#define DATA_BITS       8
#define STOP_BITS       1

#define MAX_RETRIES      3

/* Special firmware response codes */
#define FW_CRC_ERROR        0xFFFE  /* Firmware signals it received a bad CRC */

static char verified_port[64] = {0};
static int  port_verified     = 0;
static const char* NO_COM_PORT =
    "{ \"ERROR\": \"No device detected. Consider reconnecting device\" }";

/* Stream port state.
 * IMPORTANT: on this hardware the stream port does not answer any handshake
 * until AFTER the device has received StartStreamingQuaternionData over the
 * command port. It must be discovered AFTER sending that command, never
 * before — see run_quat_streaming_test(). */
static char stream_port[64] = {0};

#define STREAM_HANDSHAKE_HEADER 0x4000
#define STREAM_HANDSHAKE_ACK    0x2000
#define QUAT_STREAM_STOP_ACK    0x5501
#define RECV_STREAM_STOP_ACK    0x5503
#define ERPM_STREAM_STOP_ACK    0x5505
#define STREAM_READ_TIMEOUT_MS  2000
#define STREAM_MIN_PACKETS      3   /* number of valid data packets required to call streaming "working" */


#pragma region Command Mapping
/* Copied verbatim from USBCommunication.c so this stays a single-file,
 * dependency-free test binary. Keep this in sync with the backend file -
 * if you add a command there, add a matching test case below. */
unsigned short map_command(const char* command) {

    if (strcmp(command, "GetConnection") == 0)              return 0x8000;

    if (strcmp(command, "VoltMeterSource") == 0)            return 0x8001;
    if (strcmp(command, "CurrentMeterSource") == 0)         return 0x8002;
    if (strcmp(command, "MinCellVoltage") == 0)             return 0x8003;
    if (strcmp(command, "WarningCellVoltage") == 0)         return 0x8004;
    if (strcmp(command, "BatteryCapacity") == 0)            return 0x8005;
    if (strcmp(command, "VoltageCalibrationOffset") == 0)   return 0x8006;
    if (strcmp(command, "CurrentScale") == 0)               return 0x8007;
    if (strcmp(command, "CurrentOffset") == 0)              return 0x8008;

    if (strcmp(command, "GetInitialValuesVolt") == 0)       return 0x8009;

    if (strcmp(command, "GetPowerStateConnection") == 0)    return 0x800A;
    if (strcmp(command, "GetPowerStateBatVolt") == 0)       return 0x800B;
    if (strcmp(command, "GetPowerStatemAhUsed") == 0)       return 0x800C;
    if (strcmp(command, "GetPowerStateCurrentDraw") == 0)   return 0x800D;

    if (strcmp(command, "GetSetupPortPageData") == 0)       return 0x8100;
    if (strcmp(command, "SetAccelCal") == 0)                return 0x8101;
    if (strcmp(command, "SetGyroCal") == 0)                 return 0x8102;
    if (strcmp(command, "SetMagCal") == 0)                  return 0x8103;
    if (strcmp(command, "SetResetCalToDefault") == 0)       return 0x8104;
    if (strcmp(command, "SetAngleMode") == 0)               return 0x8105;

    if (strcmp(command, "GetHomePageData") == 0)            return 0x8200;
    if (strcmp(command, "GetFirmwareVersion") == 0)         return 0x8201;
    if (strcmp(command, "SetPilotName") == 0)               return 0x8202;
    if (strcmp(command, "SetDroneName") == 0)               return 0x8203;

    if (strcmp(command, "GetMotorPage") == 0)               return 0x8400;
    if (strcmp(command, "GetDShotSpeed") == 0)              return 0x8401;
    if (strcmp(command, "SetMotorStop") == 0)               return 0x8402;
    if (strcmp(command, "ReleaseMotorStop") == 0)           return 0x8403;
    if (strcmp(command, "SetUARTTelemetryLineEnabled") == 0) return 0x8404;
    if (strcmp(command, "SetUARTTelemetryLineDisabled") == 0) return 0x8405;
    if (strcmp(command, "SetMotorIdle") == 0)               return 0x840E;

    if (strcmp(command, "SetMotorsRevered") == 0)           return 0x8406;
    if (strcmp(command, "SetMotorsDefault") == 0)           return 0x8407;

    if (strcmp(command, "SetMotorOneThrottle") == 0)        return 0x8408;
    if (strcmp(command, "SetMotorTwoThrottle") == 0)        return 0x8409;
    if (strcmp(command, "SetMotorThreeThrottle") == 0)      return 0x840A;
    if (strcmp(command, "SetMotorFourThrottle") == 0)       return 0x840B;
    if (strcmp(command, "SetMotorThrottleMaster") == 0)     return 0x840F;

    if (strcmp(command, "SetMotorControlEnable") == 0)      return 0x840C;
    if (strcmp(command, "SetMotorControlDisable") == 0)     return 0x840D;

    if (strcmp(command, "GetHomePageData") == 0)            return 0x8200;
    if (strcmp(command, "GetFirmwareVersion") == 0)         return 0x8201;
    if (strcmp(command, "SetPilotName") == 0)               return 0x8202;
    if (strcmp(command, "SetDroneName") == 0)               return 0x8203;

    if (strcmp(command, "StartStreamingQuaternionData") == 0) return 0x8500;
    if (strcmp(command, "StopStreamingQuaternionData") == 0)  return 0x8501;
    if (strcmp(command, "StartReceiverStream") == 0)        return 0x8502;
    if (strcmp(command, "StopReceiverStream") == 0)         return 0x8503;
    if (strcmp(command, "StartFlightLogStream") == 0)       return 0x8504;
    if (strcmp(command, "StopFlightLogStream") == 0)        return 0x8505;
    if (strcmp(command, "StartERPMStream") == 0)            return 0x8506;
    if (strcmp(command, "StopERPMStream") == 0)             return 0x8507;

    if (strcmp(command, "GetReceiverPage") == 0)            return 0x8600;
    if (strcmp(command, "SetStickMin") == 0)                return 0x8601;
    if (strcmp(command, "SetStickCenter") == 0)             return 0x8602;
    if (strcmp(command, "SetStickMax") == 0)                return 0x8603;

    if (strcmp(command, "GetUnitTests") == 0)               return 0x8700;

    if (strcmp(command, "GetFlightLogsSize") == 0)          return 0x8800;
    if (strcmp(command, "ClearFlightLogs") == 0)            return 0x8801;    

    return 0xFFFF;  /* Unknown command */
}
#pragma endregion


#pragma region Helper Functions

int check(enum sp_return result) {
    char* error_message;
    switch (result) {
        case SP_ERR_ARG:
            printf("Error: Invalid argument.\n");
            abort();
        case SP_ERR_FAIL:
            error_message = sp_last_error_message();
            printf("Error: Failed: %s\n", error_message);
            sp_free_error_message(error_message);
            abort();
        case SP_ERR_SUPP:
            printf("Error: Not supported.\n");
            abort();
        case SP_ERR_MEM:
            printf("Error: Couldn't allocate memory.\n");
            abort();
        case SP_OK:
        default:
            return result;
    }
}

uint16_t CRC_crc16_ccitt(uint8_t* data, uint16_t length) {
    uint16_t crc  = 0xFFFFu;
    uint16_t poly = 0x1021u;

    for (uint16_t i = 0; i < length; i++) {
        crc ^= (data[i] << 8);
        for (uint8_t j = 0; j < 8; j++) {
            crc = (crc & 0x8000) ? (crc << 1) ^ poly : crc << 1;
        }
    }
    return crc;
}

static int is_error_result(const char* result) {
    if (result == NULL) return 1;
    if (strstr(result, "\"ERROR\"") != NULL) return 1;
    return 0;
}

#pragma endregion


#pragma region Port Interactions
/* find_com_port() and write_to_port() copied verbatim from
 * USBCommunication.c - this is the same response validation the interactive
 * frontend relies on (packet-length check, CRC-16 check, FW_CRC_ERROR check,
 * 0x5xxx response-header-family check), so a test "passes" exactly when the
 * real backend would have accepted the response. */

int find_com_port(unsigned short handshake_header,
                  unsigned short expected_ack,
                  char* out_port_name,
                  size_t max_len,
                  const char* skip_port) {

    struct sp_port** port_list;
    if (sp_list_ports(&port_list) != SP_OK) {
        printf("Failed to list ports\n");
        return 0;
    }

    for (int i = 0; port_list[i] != NULL; i++) {
        struct sp_port* port = port_list[i];
        const char* port_name = sp_get_port_name(port);

        if (skip_port && strcmp(port_name, skip_port) == 0) {
            printf("Skipping %s\n", port_name);
            continue;
        }

        printf("Testing %s...\n", port_name);

        if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) continue;

        sp_set_baudrate(port, BAUD_RATE);
        sp_set_bits(port, DATA_BITS);
        sp_set_parity(port, SP_PARITY_NONE);
        sp_set_stopbits(port, STOP_BITS);

        unsigned char packet[8];
        int index = 0;

        packet[index++] = (handshake_header >> 8) & 0xFF;
        packet[index++] =  handshake_header        & 0xFF;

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

        unsigned char response[64];
        int bytes_read = sp_blocking_read(port, response, 6, 1000);
        if (bytes_read != 6) {
            printf("Failed to read header/length\n");
            sp_close(port);
            continue;
        }

        uint32_t payload_crc_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];

        int remaining = payload_crc_length;
        int offset = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, response + offset, remaining, 1000);
            if (n <= 0) { printf("Failed to read remaining bytes\n"); break; }
            offset += n;
            remaining -= n;
        }
        bytes_read = offset;

        uint32_t response_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];
        if (bytes_read != (int)(2 + 4 + response_length)) {
            printf("Packet size is not expected length\n");
            sp_close(port);
            continue;
        }

        if (bytes_read >= 8) {
            uint16_t received_crc = (response[bytes_read - 2] << 8) | response[bytes_read - 1];
            uint16_t computed_crc = CRC_crc16_ccitt(response, bytes_read - 2);
            if (received_crc != computed_crc) {
                printf("Handshake CRC failed — expected %04X, got %04X\n",
                       computed_crc, received_crc);
                sp_close(port);
                continue;
            }
        }

        if (bytes_read >= 2) {
            unsigned short response_header = (response[0] << 8) | response[1];
            if (response_header == expected_ack) {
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

char* write_to_port(const char* port_name, unsigned short header,
                    const unsigned char* payload, int payload_length) {

    struct sp_port* port;
    char* json_string_heap = NULL;
    unsigned char response[4096];
    int bytes_read = 0;
    int success    = 0;

    if (sp_get_port_by_name(port_name, &port) != SP_OK) {
        printf("Failed to get port name\n");
        return strdup(NO_COM_PORT);
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("Failed to open port\n");
        sp_free_port(port);
        return strdup(NO_COM_PORT);
    }

    sp_flush(port, SP_BUF_INPUT);
    sp_flush(port, SP_BUF_OUTPUT);
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));

    for (int attempt = 0; attempt < MAX_RETRIES; attempt++) {

        memset(response, 0, sizeof(response));
        bytes_read = 0;

        if (sp_flush(port, SP_BUF_BOTH) != SP_OK) {
            printf("Flush failed on attempt %d — reopening port\n", attempt + 1);
            sp_close(port);
            sp_free_port(port);
            if (sp_get_port_by_name(port_name, &port) != SP_OK)
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
                sp_free_port(port);
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            }
            check(sp_set_baudrate(port, BAUD_RATE));
            check(sp_set_bits(port, DATA_BITS));
            check(sp_set_parity(port, SP_PARITY_NONE));
            check(sp_set_stopbits(port, STOP_BITS));
        }

        unsigned char packet[4096];
        int index = 0;

        packet[index++] = (header >> 8) & 0xFF;
        packet[index++] =  header        & 0xFF;

        uint32_t length = (uint32_t)(payload_length + 2);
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

        int bytes_written = sp_blocking_write(port, packet, index, 1000);

        if (bytes_written < 0) {
            char* err = sp_last_error_message();
            printf("Write error: %s\n", err);
            sp_free_error_message(err);
            continue;
        }
        if (bytes_written != index) { printf("Short write — retrying\n"); continue; }

        bytes_read = sp_blocking_read(port, response, 6, 1000);
        if (bytes_read != 6) {
            printf("Failed to read header/length (got %d) — retrying\n", bytes_read);
            continue;
        }

        uint32_t payload_crc_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];

        int remaining = payload_crc_length;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, response + offset, remaining, 1000);
            if (n <= 0) { printf("Failed to read remaining bytes\n"); break; }
            offset    += n;
            remaining -= n;
        }
        bytes_read = offset;

        if (bytes_read < 8) { printf("Packet too small — retrying\n"); continue; }

        uint32_t response_length =
            ((uint32_t)response[2] << 24) | ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] <<  8) |  (uint32_t)response[5];
        if (bytes_read != (int)(2 + 4 + response_length)) {
            printf("Packet size mismatch — retrying\n");
            continue;
        }

        uint16_t received_crc = (response[bytes_read - 2] << 8) | response[bytes_read - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(response, bytes_read - 2);
        if (received_crc != computed_crc) {
            printf("CRC mismatch — retrying (%04X vs %04X)\n", computed_crc, received_crc);
            continue;
        }

        unsigned short response_header = (response[0] << 8) | response[1];

        if (response_header == FW_CRC_ERROR) {
            printf("FW CRC error — retrying\n");
            continue;
        }

        if ((response_header & 0xF000) != 0x5000) {
            printf("Unexpected response header — retrying\n");
            continue;
        }

        success = 1;
        break;
    }

    if (!success) {
        sp_close(port);
        sp_free_port(port);
        return strdup("{ \"ERROR\": \"Communication failed\" }");
    }

    if (bytes_read > 8) {
        int json_length = bytes_read - 8;
        json_string_heap = (char*)malloc(json_length + 1);
        if (!json_string_heap) {
            sp_close(port);
            sp_free_port(port);
            return NULL;
        }
        memcpy(json_string_heap, &response[6], json_length);
        json_string_heap[json_length] = '\0';
    }

    sp_close(port);
    sp_free_port(port);
    return json_string_heap;
}

#pragma endregion


#pragma region Test Table

typedef enum { CAT_SAFE, CAT_MOTOR, CAT_DESTRUCTIVE, CAT_LAST } TestCategory;

typedef struct {
    const char*          test_name;   /* shown in console/log */
    const char*          command;     /* passed to map_command() */
    const unsigned char* payload;     /* NULL for no-payload (Get*) commands */
    int                  payload_length;
    TestCategory         category;
} TestCase;

/* Convenience macro for literal string payloads: PAYLOAD("1") expands to
 * (const unsigned char*)"1", 1  — the two positional fields write_to_port needs. */
#define PAYLOAD(s) (const unsigned char*)(s), (int)(sizeof(s) - 1)

/* Edit the payload values below to match values that are actually valid for
 * your firmware — these are placeholders. Add a row here whenever you add a
 * command to map_command() in USBCommunication.c so the two stay in sync. */
static const TestCase g_tests[] = {

    /* --- Connection --- */
    { "Connection Handshake",         "GetConnection",                NULL, 0,              CAT_SAFE },

    /* --- Power & Battery --- */
    { "Volt Meter Source",            "VoltMeterSource",              PAYLOAD("1"),         CAT_SAFE },
    { "Current Meter Source",         "CurrentMeterSource",           PAYLOAD("1"),         CAT_SAFE },
    { "Min Cell Voltage",             "MinCellVoltage",               PAYLOAD("3.30"),      CAT_SAFE },
    { "Warning Cell Voltage",         "WarningCellVoltage",           PAYLOAD("3.50"),      CAT_SAFE },
    { "Battery Capacity",             "BatteryCapacity",              PAYLOAD("1500"),      CAT_SAFE },
    { "Voltage Calibration Offset",   "VoltageCalibrationOffset",     PAYLOAD("0"),         CAT_SAFE },
    { "Current Scale",                "CurrentScale",                 PAYLOAD("1.0"),       CAT_SAFE },
    { "Current Offset",               "CurrentOffset",                PAYLOAD("0"),         CAT_SAFE },
    { "Get Initial Values (Volt)",    "GetInitialValuesVolt",         NULL, 0,              CAT_SAFE },
    { "Power State Connection",       "GetPowerStateConnection",      NULL, 0,              CAT_SAFE },
    { "Power State Battery Volt",     "GetPowerStateBatVolt",         NULL, 0,              CAT_SAFE },
    { "Power State mAh Used",         "GetPowerStatemAhUsed",         NULL, 0,              CAT_SAFE },
    { "Power State Current Draw",     "GetPowerStateCurrentDraw",     NULL, 0,              CAT_SAFE },

    /* --- Setup & Ports --- */
    { "Setup/Ports Page Data",        "GetSetupPortPageData",         NULL, 0,              CAT_SAFE },
    { "Accel Calibration",            "SetAccelCal",                  NULL, 0,              CAT_SAFE },
    { "Gyro Calibration",             "SetGyroCal",                   NULL, 0,              CAT_SAFE },
    { "Mag Calibration",              "SetMagCal",                    NULL, 0,              CAT_SAFE },
    { "Reset Calibration to Default", "SetResetCalToDefault",         NULL, 0,              CAT_DESTRUCTIVE },
    { "Angle Mode Calibration",       "SetAngleMode",                 NULL, 0,              CAT_SAFE },

    /* --- Home Page --- */
    { "Home Page Data",               "GetHomePageData",              NULL, 0,              CAT_SAFE },
    { "Firmware Version",             "GetFirmwareVersion",           NULL, 0,              CAT_SAFE },
    { "Pilot Name",                   "SetPilotName",                 PAYLOAD("TestPilot"), CAT_SAFE },
    { "Drone Name",                   "SetDroneName",                 PAYLOAD("TestDrone"), CAT_SAFE },

    /* --- Motors (gated behind confirmation — these can move the motors) --- */
    { "Motor Page Data",              "GetMotorPage",                 NULL, 0,             CAT_SAFE  },
    { "DShot Speed",                  "GetDShotSpeed",                NULL, 0,             CAT_SAFE  },
    { "Motor Stop",                   "SetMotorStop",                 NULL, 0,             CAT_MOTOR },
    { "Release Motor Stop",           "ReleaseMotorStop",             NULL, 0,             CAT_MOTOR },
    { "UART Telemetry Enable",        "SetUARTTelemetryLineEnabled",  NULL, 0,             CAT_SAFE  },
    { "UART Telemetry Disable",       "SetUARTTelemetryLineDisabled", NULL, 0,             CAT_SAFE  },
    { "Motor Idle",                   "SetMotorIdle",                 NULL, 0,             CAT_MOTOR },
    { "Motors Reversed",              "SetMotorsRevered",             NULL, 0,             CAT_MOTOR },
    { "Motors Default Direction",     "SetMotorsDefault",             NULL, 0,             CAT_MOTOR },
    { "Motor One Throttle",           "SetMotorOneThrottle",          PAYLOAD("0"),        CAT_MOTOR },
    { "Motor Two Throttle",           "SetMotorTwoThrottle",          PAYLOAD("0"),        CAT_MOTOR },
    { "Motor Three Throttle",         "SetMotorThreeThrottle",        PAYLOAD("0"),        CAT_MOTOR },
    { "Motor Four Throttle",          "SetMotorFourThrottle",         PAYLOAD("0"),        CAT_MOTOR },
    { "Motor Throttle Master",        "SetMotorThrottleMaster",       PAYLOAD("0"),        CAT_MOTOR },
    { "Motor Control Enable",         "SetMotorControlEnable",        NULL, 0,             CAT_MOTOR },
    { "Motor Control Disable",        "SetMotorControlDisable",       NULL, 0,             CAT_SAFE  },

    /* --- Receiver Page --- */
    { "Receiver Page Data",           "GetReceiverPage",              NULL, 0,             CAT_SAFE  },
    { "Minimum Stick Value",          "SetStickMin",                  NULL, 0,             CAT_SAFE  },
    { "Center Stick Value",           "SetStickCenter",               NULL, 0,             CAT_SAFE  },
    { "Maximum Stick Value",          "SetStickMax",                  NULL, 0,             CAT_SAFE  },

    /* --- Firmware Unit Testing  --- */
    { "Get Unit Tests",               "GetUnitTests",                 NULL, 0,             CAT_SAFE  },

    /* --- Flight Logs  --- */
    { "Flight Logs Usage",            "GetFlightLogsSize",            NULL, 0,             CAT_SAFE  },
    { "Clear Flight Logs",            "ClearFlightLogs",              NULL, 0,             CAT_LAST  },
    
};

/* Quaternion streaming is NOT in the table above — it's handled by the
 * dedicated run_quat_streaming_test() below instead of the generic test loop.
 * Reasons:
 *   1. The stream port only responds to its handshake AFTER the device has
 *      received StartStreamingQuaternionData over the command port — it
 *      can't be found up front the way every other test's target port can.
 *   2. A meaningful pass/fail here means actually reading and CRC-validating
 *      live quaternion packets on the stream port, not just checking the
 *      command-port ACK, which the generic loop doesn't do. */

#pragma endregion


#pragma region Test Runner

static int ask_yes_no(const char* prompt) {
    char resp[8];
    printf("%s (y/n): ", prompt);
    fflush(stdout);
    if (!fgets(resp, sizeof(resp), stdin)) return 0;
    return (resp[0] == 'y' || resp[0] == 'Y');
}

/*
 * run_quat_streaming_test() - full round-trip validation of quaternion streaming.
 *
 * Unlike the generic test loop, this:
 *   1. Sends StartStreamingQuaternionData over the (already-verified) command port.
 *   2. ONLY THEN searches for the stream port, since it doesn't respond to its
 *      handshake until the device has received the start command.
 *   3. Opens the stream port directly and reads the start-streaming ack packet,
 *      exactly as stream_thread() does in USBCommunication.c.
 *   4. Reads STREAM_MIN_PACKETS real data packets and CRC-validates each one,
 *      so a pass means actual quaternion data was flowing, not just an ACK.
 *   5. Sends StopStreamingQuaternionData over the command port regardless of
 *      the outcome above, so the device isn't left thinking it should stream.
 *
 * Writes a [FAIL] entry to `log` (with the specific step and reason) on any
 * failure. Returns 1 on pass, 0 on fail.
 */
static int run_quat_streaming_test(FILE* log) {
    printf("%-38s ", "Quaternion Data Streaming");
    fflush(stdout);

    unsigned short quat_start_header = map_command("StartStreamingQuaternionData");
    unsigned short quat_stop_header  = map_command("StopStreamingQuaternionData");

    /* Step 1: send the start command over the command port */
    char* start_result = write_to_port(verified_port, quat_start_header, NULL, 0);
    if (is_error_result(start_result)) {
        printf("[FAIL] %s\n", start_result ? start_result : "(no response)");
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Sending start-streaming command\n");
            fprintf(log, "         Reason: %s\n\n", start_result ? start_result : "No response received from device");
        }
        if (start_result) free(start_result);
        return 0;
    }
    if (start_result) free(start_result);

    /* Step 2: the stream port only becomes active once the device has
     * received the start command above — search for it now, not before. */
    if (!find_com_port(STREAM_HANDSHAKE_HEADER, STREAM_HANDSHAKE_ACK,
                        stream_port, sizeof(stream_port), verified_port)) {
        printf("[FAIL] Stream port never responded to handshake after start command\n");
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Locating stream port\n");
            fprintf(log, "         Reason: No port answered the 0x%04X handshake after StartStreamingQuaternionData was sent\n\n",
                    STREAM_HANDSHAKE_HEADER);
        }
        char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 3: open the stream port directly (same setup as stream_thread()) */
    struct sp_port* port;
    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("[FAIL] Could not get handle for stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_get_port_by_name failed for %s\n\n", stream_port);
        }
        char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("[FAIL] Could not open stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_open failed for %s\n\n", stream_port);
        }
        sp_free_port(port);
        char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    /* Step 4: read the start-streaming ack packet */
    unsigned char ack_buf[256];
    int ack_read = sp_blocking_read(port, ack_buf, 6, STREAM_READ_TIMEOUT_MS);
    if (ack_read != 6) {
        printf("[FAIL] Timed out waiting for stream start-ack header\n");
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Expected 6-byte header, got %d bytes\n\n", ack_read);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    uint32_t ack_payload_len =
        ((uint32_t)ack_buf[2] << 24) | ((uint32_t)ack_buf[3] << 16) |
        ((uint32_t)ack_buf[4] <<  8) |  (uint32_t)ack_buf[5];
    int ack_remaining = (int)ack_payload_len;
    int ack_offset    = 6;
    while (ack_remaining > 0 && ack_offset < (int)sizeof(ack_buf)) {
        int n = sp_blocking_read(port, ack_buf + ack_offset, ack_remaining, 1000);
        if (n <= 0) break;
        ack_offset    += n;
        ack_remaining -= n;
    }

    unsigned short ack_header = (ack_buf[0] << 8) | ack_buf[1];
    if ((ack_header & 0xF000) != 0x2000) {
        printf("[FAIL] Unexpected stream start-ack header 0x%04X\n", ack_header);
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Header 0x%04X is not in the 0x2000 family\n\n", ack_header);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 5: read real data packets and CRC-validate each one */
    unsigned char buffer[2048];
    int valid_packets = 0;
    int attempts       = 0;
    const int max_attempts = STREAM_MIN_PACKETS * 10; /* generous ceiling for dropped reads */

    while (valid_packets < STREAM_MIN_PACKETS && attempts < max_attempts) {
        attempts++;

        int header_read = sp_blocking_read(port, buffer, 6, STREAM_READ_TIMEOUT_MS);
        if (header_read != 6) continue;

        unsigned short data_header = (buffer[0] << 8) | buffer[1];
        if (data_header == QUAT_STREAM_STOP_ACK) break; /* shouldn't happen yet, but bail safely */
        if ((data_header & 0xF000) != 0x2000) continue;

        uint32_t payload_crc_len =
            ((uint32_t)buffer[2] << 24) | ((uint32_t)buffer[3] << 16) |
            ((uint32_t)buffer[4] <<  8) |  (uint32_t)buffer[5];
        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6) continue;

        int remaining = (int)payload_crc_len;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 500);
            if (n <= 0) break;
            offset    += n;
            remaining -= n;
        }
        int total_bytes = offset;
        if (total_bytes < 8) continue;

        uint16_t received_crc = (buffer[total_bytes - 2] << 8) | buffer[total_bytes - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, total_bytes - 2);
        if (received_crc != computed_crc) continue;

        valid_packets++;
    }

    sp_close(port);
    sp_free_port(port);

    /* Step 6: always send the stop command, regardless of read outcome,
     * so the device isn't left thinking it should keep streaming. */
    char* stop_result = write_to_port(verified_port, quat_stop_header, NULL, 0);
    int stop_ok = !is_error_result(stop_result);
    if (!stop_ok && log) {
        fprintf(log, "[WARN] Quaternion Data Streaming\n");
        fprintf(log, "         Step:   Sending stop-streaming command\n");
        fprintf(log, "         Reason: %s\n\n", stop_result ? stop_result : "No response received from device");
    }
    if (stop_result) free(stop_result);

    if (valid_packets < STREAM_MIN_PACKETS) {
        printf("[FAIL] Only received %d/%d valid quaternion packets\n", valid_packets, STREAM_MIN_PACKETS);
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Reading quaternion data packets\n");
            fprintf(log, "         Reason: Only %d/%d packets passed CRC validation within %d read attempts\n\n",
                    valid_packets, STREAM_MIN_PACKETS, max_attempts);
        }
        return 0;
    }

    if (!stop_ok) {
        printf("[FAIL] Data streamed correctly but stop command was not acknowledged\n");
        if (log) {
            fprintf(log, "[FAIL] Quaternion Data Streaming\n");
            fprintf(log, "         Step:   Sending stop-streaming command\n");
            fprintf(log, "         Reason: Streaming and CRC checks passed, but the stop command was not acknowledged\n\n");
        }
        return 0;
    }

    printf("[PASS]\n");
    return 1;
}

static int run_receiver_streaming_test(FILE* log) {
    printf("%-38s ", "Receiver Data Streaming");
    fflush(stdout);

    unsigned short recv_start_header = map_command("StartReceiverStream");
    unsigned short recv_stop_header  = map_command("StopReceiverStream");

    /* Step 1: locate the stream port now that streaming has been started */
    if (!find_com_port(STREAM_HANDSHAKE_HEADER, STREAM_HANDSHAKE_ACK,
                       stream_port, sizeof(stream_port), verified_port)) {
        printf("[FAIL] Stream port never responded to handshake after start command\n");
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Locating stream port\n");
            fprintf(log, "         Reason: No port answered the 0x%04X handshake after StartReceiverStream was sent\n\n",
                    STREAM_HANDSHAKE_HEADER);
        }
        char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 2: send the start command over the command port */
    char* start_result = write_to_port(verified_port, recv_start_header, NULL, 0);
    if (is_error_result(start_result)) {
        printf("[FAIL] %s\n", start_result ? start_result : "(no response)");
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Sending start-streaming command\n");
            fprintf(log, "         Reason: %s\n\n", start_result ? start_result : "No response received from device");
        }
        if (start_result) free(start_result);
        return 0;
    }
    if (start_result) free(start_result);

    /* Step 3: open the stream port */
    struct sp_port* port;
    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("[FAIL] Could not get handle for stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_get_port_by_name failed for %s\n\n", stream_port);
        }
        char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("[FAIL] Could not open stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_open failed for %s\n\n", stream_port);
        }
        sp_free_port(port);
        char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    /* Step 4: read the start-streaming ack packet */
    unsigned char ack_buf[256];
    int ack_read = sp_blocking_read(port, ack_buf, 6, STREAM_READ_TIMEOUT_MS);
    if (ack_read != 6) {
        printf("[FAIL] Timed out waiting for stream start-ack header\n");
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Expected 6-byte header, got %d bytes\n\n", ack_read);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    uint32_t ack_payload_len =
        ((uint32_t)ack_buf[2] << 24) | ((uint32_t)ack_buf[3] << 16) |
        ((uint32_t)ack_buf[4] <<  8) |  (uint32_t)ack_buf[5];
    int ack_remaining = (int)ack_payload_len;
    int ack_offset    = 6;
    while (ack_remaining > 0 && ack_offset < (int)sizeof(ack_buf)) {
        int n = sp_blocking_read(port, ack_buf + ack_offset, ack_remaining, 1000);
        if (n <= 0) break;
        ack_offset    += n;
        ack_remaining -= n;
    }

    unsigned short ack_header = (ack_buf[0] << 8) | ack_buf[1];
    if ((ack_header & 0xF000) != 0x2000) {
        printf("[FAIL] Unexpected stream start-ack header 0x%04X\n", ack_header);
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Header 0x%04X is not in the 0x2000 family\n\n", ack_header);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 5: read real data packets, CRC-validate each, and confirm they
     * contain receiver data (not quaternion data or anything else). */
    unsigned char buffer[2048];
    int valid_packets = 0;
    int attempts       = 0;
    const int max_attempts = STREAM_MIN_PACKETS * 10;

    while (valid_packets < STREAM_MIN_PACKETS && attempts < max_attempts) {
        attempts++;

        int header_read = sp_blocking_read(port, buffer, 6, STREAM_READ_TIMEOUT_MS);
        if (header_read != 6) continue;

        unsigned short data_header = (buffer[0] << 8) | buffer[1];
        if (data_header == RECV_STREAM_STOP_ACK) break;
        if ((data_header & 0xF000) != 0x2000) continue;

        uint32_t payload_crc_len =
            ((uint32_t)buffer[2] << 24) | ((uint32_t)buffer[3] << 16) |
            ((uint32_t)buffer[4] <<  8) |  (uint32_t)buffer[5];
        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6) continue;

        int remaining = (int)payload_crc_len;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 500);
            if (n <= 0) break;
            offset    += n;
            remaining -= n;
        }
        int total_bytes = offset;
        if (total_bytes < 8) continue;

        uint16_t received_crc = (buffer[total_bytes - 2] << 8) | buffer[total_bytes - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, total_bytes - 2);
        if (received_crc != computed_crc) continue;

        /* Content check: overwrite the CRC bytes with a terminator and look
         * for the key the firmware adds in Start_StreamReceiver. */
        buffer[total_bytes - 2] = '\0';
        if (strstr((const char*)&buffer[6], "ReceiverData") == NULL) continue;

        valid_packets++;
    }

    sp_close(port);
    sp_free_port(port);

    /* Step 6: always send the stop command */
    char* stop_result = write_to_port(verified_port, recv_stop_header, NULL, 0);
    int stop_ok = !is_error_result(stop_result);
    if (!stop_ok && log) {
        fprintf(log, "[WARN] Receiver Data Streaming\n");
        fprintf(log, "         Step:   Sending stop-streaming command\n");
        fprintf(log, "         Reason: %s\n\n", stop_result ? stop_result : "No response received from device");
    }
    if (stop_result) free(stop_result);

    if (valid_packets < STREAM_MIN_PACKETS) {
        printf("[FAIL] Only received %d/%d valid receiver packets\n", valid_packets, STREAM_MIN_PACKETS);
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Reading receiver data packets\n");
            fprintf(log, "         Reason: Only %d/%d packets passed CRC and content validation within %d read attempts\n\n",
                    valid_packets, STREAM_MIN_PACKETS, max_attempts);
        }
        return 0;
    }

    if (!stop_ok) {
        printf("[FAIL] Data streamed correctly but stop command was not acknowledged\n");
        if (log) {
            fprintf(log, "[FAIL] Receiver Data Streaming\n");
            fprintf(log, "         Step:   Sending stop-streaming command\n");
            fprintf(log, "         Reason: Streaming and validation passed, but the stop command was not acknowledged\n\n");
        }
        return 0;
    }

    printf("[PASS]\n");
    return 1;
}

static int run_erpm_streaming_test(FILE* log) {
    printf("%-38s ", "ERPM Data Streaming");
    fflush(stdout);

    unsigned short erpm_start_header = map_command("StartERPMStream");
    unsigned short erpm_stop_header  = map_command("StopERPMStream");

    /* Step 1: locate the stream port now that streaming has been started */
    if (!find_com_port(STREAM_HANDSHAKE_HEADER, STREAM_HANDSHAKE_ACK,
                       stream_port, sizeof(stream_port), verified_port)) {
        printf("[FAIL] Stream port never responded to handshake after start command\n");
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Locating stream port\n");
            fprintf(log, "         Reason: No port answered the 0x%04X handshake after StartERPMStream was sent\n\n",
                    STREAM_HANDSHAKE_HEADER);
        }
        char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 2: send the start command over the command port */
    char* start_result = write_to_port(verified_port, erpm_start_header, NULL, 0);
    if (is_error_result(start_result)) {
        printf("[FAIL] %s\n", start_result ? start_result : "(no response)");
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Sending start-streaming command\n");
            fprintf(log, "         Reason: %s\n\n", start_result ? start_result : "No response received from device");
        }
        if (start_result) free(start_result);
        return 0;
    }
    if (start_result) free(start_result);

    /* Step 3: open the stream port */
    struct sp_port* port;
    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("[FAIL] Could not get handle for stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_get_port_by_name failed for %s\n\n", stream_port);
        }
        char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("[FAIL] Could not open stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_open failed for %s\n\n", stream_port);
        }
        sp_free_port(port);
        char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    /* Step 4: read the start-streaming ack packet */
    unsigned char ack_buf[256];
    int ack_read = sp_blocking_read(port, ack_buf, 6, STREAM_READ_TIMEOUT_MS);
    if (ack_read != 6) {
        printf("[FAIL] Timed out waiting for stream start-ack header\n");
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Expected 6-byte header, got %d bytes\n\n", ack_read);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    uint32_t ack_payload_len =
        ((uint32_t)ack_buf[2] << 24) | ((uint32_t)ack_buf[3] << 16) |
        ((uint32_t)ack_buf[4] <<  8) |  (uint32_t)ack_buf[5];
    int ack_remaining = (int)ack_payload_len;
    int ack_offset    = 6;
    while (ack_remaining > 0 && ack_offset < (int)sizeof(ack_buf)) {
        int n = sp_blocking_read(port, ack_buf + ack_offset, ack_remaining, 1000);
        if (n <= 0) break;
        ack_offset    += n;
        ack_remaining -= n;
    }

    unsigned short ack_header = (ack_buf[0] << 8) | ack_buf[1];
    if ((ack_header & 0xF000) != 0x2000) {
        printf("[FAIL] Unexpected stream start-ack header 0x%04X\n", ack_header);
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Reading start-ack from stream port\n");
            fprintf(log, "         Reason: Header 0x%04X is not in the 0x2000 family\n\n", ack_header);
        }
        sp_close(port); sp_free_port(port);
        char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 5: read real data packets, CRC-validate each, and confirm they
     * contain receiver data (not quaternion data or anything else). */
    unsigned char buffer[2048];
    int valid_packets = 0;
    int attempts       = 0;
    const int max_attempts = STREAM_MIN_PACKETS * 10;

    while (valid_packets < STREAM_MIN_PACKETS && attempts < max_attempts) {
        attempts++;

        int header_read = sp_blocking_read(port, buffer, 6, STREAM_READ_TIMEOUT_MS);
        if (header_read != 6) continue;

        unsigned short data_header = (buffer[0] << 8) | buffer[1];
        if (data_header == ERPM_STREAM_STOP_ACK) break;
        if ((data_header & 0xF000) != 0x2000) continue;

        uint32_t payload_crc_len =
            ((uint32_t)buffer[2] << 24) | ((uint32_t)buffer[3] << 16) |
            ((uint32_t)buffer[4] <<  8) |  (uint32_t)buffer[5];
        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6) continue;

        int remaining = (int)payload_crc_len;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 500);
            if (n <= 0) break;
            offset    += n;
            remaining -= n;
        }
        int total_bytes = offset;
        if (total_bytes < 8) continue;

        uint16_t received_crc = (buffer[total_bytes - 2] << 8) | buffer[total_bytes - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, total_bytes - 2);
        if (received_crc != computed_crc) continue;

        /* Content check: overwrite the CRC bytes with a terminator and look
         * for the key the firmware adds in Start_StreamReceiver. */
        buffer[total_bytes - 2] = '\0';
        if (strstr((const char*)&buffer[6], "ERPMData") == NULL) continue;

        valid_packets++;
    }

    sp_close(port);
    sp_free_port(port);

    /* Step 6: always send the stop command */
    char* stop_result = write_to_port(verified_port, erpm_stop_header, NULL, 0);
    int stop_ok = !is_error_result(stop_result);
    if (!stop_ok && log) {
        fprintf(log, "[WARN] ERPM Data Streaming\n");
        fprintf(log, "         Step:   Sending stop-streaming command\n");
        fprintf(log, "         Reason: %s\n\n", stop_result ? stop_result : "No response received from device");
    }
    if (stop_result) free(stop_result);

    if (valid_packets < STREAM_MIN_PACKETS) {
        printf("[FAIL] Only received %d/%d valid receiver packets\n", valid_packets, STREAM_MIN_PACKETS);
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Reading receiver data packets\n");
            fprintf(log, "         Reason: Only %d/%d packets passed CRC and content validation within %d read attempts\n\n",
                    valid_packets, STREAM_MIN_PACKETS, max_attempts);
        }
        return 0;
    }

    if (!stop_ok) {
        printf("[FAIL] Data streamed correctly but stop command was not acknowledged\n");
        if (log) {
            fprintf(log, "[FAIL] ERPM Data Streaming\n");
            fprintf(log, "         Step:   Sending stop-streaming command\n");
            fprintf(log, "         Reason: Streaming and validation passed, but the stop command was not acknowledged\n\n");
        }
        return 0;
    }

    printf("[PASS]\n");
    return 1;
}

static int json_get_long(const char* json, const char* key, long* out) {
    char pat[32];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(json, pat);
    if (!p) return 0;
    p = strchr(p + strlen(pat), ':');
    if (!p) return 0;
    char* end;
    long v = strtol(p + 1, &end, 10);
    if (end == p + 1) return 0;
    *out = v;
    return 1;
}

static int read_flight_log_stream(struct sp_port* port, char* reason, size_t reason_size,
                                  long* data_packets_out) {
    unsigned char buffer[4096];
    long data_packets = 0;
    long expected_seq = 0;

    for (;;) {
        if (sp_blocking_read(port, buffer, 6, STREAM_READ_TIMEOUT_MS) != 6) {
            snprintf(reason, reason_size,
                     "Timed out waiting for a packet header after %ld data packets (no end packet seen)",
                     data_packets);
            break;
        }

        uint32_t payload_crc_len =
            ((uint32_t)buffer[2] << 24) | ((uint32_t)buffer[3] << 16) |
            ((uint32_t)buffer[4] <<  8) |  (uint32_t)buffer[5];
        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6 - 1) {
            snprintf(reason, reason_size, "Invalid payload length %u in packet header 0x%02X%02X",
                     (unsigned)payload_crc_len, buffer[0], buffer[1]);
            break;
        }

        int remaining = (int)payload_crc_len;
        int offset    = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 1000);
            if (n <= 0) break;
            offset    += n;
            remaining -= n;
        }
        if (remaining > 0) {
            snprintf(reason, reason_size, "Packet truncated (%d bytes missing) after %ld data packets",
                     remaining, data_packets);
            break;
        }

        uint16_t received_crc = (buffer[offset - 2] << 8) | buffer[offset - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, offset - 2);
        if (received_crc != computed_crc) {
            snprintf(reason, reason_size, "CRC mismatch on packet %ld (%04X vs %04X)",
                     data_packets, computed_crc, received_crc);
            break;
        }

        buffer[offset - 2] = '\0';          /* terminate JSON over the CRC bytes */
        const char* json = (const char*)&buffer[6];

        if (strstr(json, "Flight Log Dump") == NULL) {
            snprintf(reason, reason_size, "Unexpected packet on stream port (header 0x%02X%02X)",
                     buffer[0], buffer[1]);
            break;
        }

        if (strstr(json, "\"done\"") != NULL) {
            long total = -1, status = -999;
            if (!json_get_long(json, "total", &total) || !json_get_long(json, "status", &status)) {
                snprintf(reason, reason_size, "End packet missing total/status fields");
                break;
            }
            if (status != 0) {
                snprintf(reason, reason_size, "Firmware ended stream with error status %ld (EEPROM read failure)", status);
                break;
            }
            if (total != data_packets) {
                snprintf(reason, reason_size,
                         "Firmware reported %ld packets but %ld were received (dropped packets)",
                         total, data_packets);
                break;
            }
            *data_packets_out = data_packets;
            return 1;                        /* success */
        }

        long seq = -1;
        if (!json_get_long(json, "packet", &seq) || seq != expected_seq) {
            snprintf(reason, reason_size, "Packet sequence gap: expected index %ld, got %ld",
                     expected_seq, seq);
            break;
        }
        expected_seq++;
        data_packets++;
    }

    *data_packets_out = data_packets;
    return 0;
}

static int run_flight_logs_streaming_test(FILE* log) {
    printf("%-38s ", "Flight Logs Streaming");
    fflush(stdout);

    unsigned short fl_start_header = map_command("StartFlightLogStream");
    unsigned short fl_stop_header  = map_command("StopFlightLogStream");

    char* s;
    s = write_to_port( verified_port, map_command( "StopStreamingQuaternionData" ), NULL, 0 ); 
    if (s) free(s);
    s = write_to_port( verified_port, map_command( "StopReceiverStream" ), NULL, 0 );
    if (s) free(s);

    /* Step 1: locate the stream port (unchanged) */
    if (!find_com_port(STREAM_HANDSHAKE_HEADER, STREAM_HANDSHAKE_ACK,
                       stream_port, sizeof(stream_port), verified_port)) {
        printf("[FAIL] Stream port never responded to handshake\n");
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Locating stream port\n");
            fprintf(log, "         Reason: No port answered the 0x%04X handshake\n\n",
                    STREAM_HANDSHAKE_HEADER);
        }
        char* stop_result = write_to_port(verified_port, fl_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }

    /* Step 2 (was Step 3): open the stream port and flush BEFORE starting (unchanged apart from order) */
    struct sp_port* port;
    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("[FAIL] Could not get handle for stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_get_port_by_name failed for %s\n\n", stream_port);
        }
        char* stop_result = write_to_port(verified_port, fl_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("[FAIL] Could not open stream port %s\n", stream_port);
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Opening stream port\n");
            fprintf(log, "         Reason: sp_open failed for %s\n\n", stream_port);
        }
        sp_free_port(port);
        char* stop_result = write_to_port(verified_port, fl_stop_header, NULL, 0);
        if (stop_result) free(stop_result);
        return 0;
    }
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    /* Step 3 (was Step 2): send the start command now that we're listening */
    char* start_result = write_to_port(verified_port, fl_start_header, NULL, 0);
    if (is_error_result(start_result)) {
        printf("[FAIL] %s\n", start_result ? start_result : "(no response)");
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Sending start-streaming command\n");
            fprintf(log, "         Reason: %s\n\n", start_result ? start_result : "No response received from device");
        }
        if (start_result) free(start_result);
        sp_close(port); sp_free_port(port);
        return 0;
    }
    if (start_result) free(start_result);

    /* Step 4: read the finite stream with the existing helper */
    char reason[256] = "";
    long data_packets = 0;
    int ok = read_flight_log_stream(port, reason, sizeof(reason), &data_packets);

    sp_close(port);
    sp_free_port(port);

    /* Step 5: always send stop (unchanged) */
    char* stop_result = write_to_port(verified_port, fl_stop_header, NULL, 0);
    int stop_ok = !is_error_result(stop_result);
    if (!stop_ok && log) {
        fprintf(log, "[WARN] Flight Logs Streaming\n");
        fprintf(log, "         Step:   Sending stop-streaming command\n");
        fprintf(log, "         Reason: %s\n\n", stop_result ? stop_result : "No response received from device");
    }
    if (stop_result) free(stop_result);

    if (!ok) {
        printf("[FAIL] %s\n", reason);
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Reading flight log packets\n");
            fprintf(log, "         Reason: %s\n\n", reason);
        }
        return 0;
    }

    if (!stop_ok) {
        printf("[FAIL] Data streamed correctly but stop command was not acknowledged\n");
        if (log) {
            fprintf(log, "[FAIL] Flight Logs Streaming\n");
            fprintf(log, "         Step:   Sending stop-streaming command\n");
            fprintf(log, "         Reason: Streaming and validation passed, but the stop command was not acknowledged\n\n");
        }
        return 0;
    }

    printf("[PASS] (%ld data packets)\n", data_packets);
    return 1;
}

static int run_table_test(const TestCase* t, FILE* log) {
    unsigned short header = map_command(t->command);
    if (header == 0xFFFF) {
        printf("[FAIL] %-32s Unknown command in map_command()\n", t->test_name);
        if (log) {
            fprintf(log, "[FAIL] %s\n", t->test_name);
            fprintf(log, "         Command: %s\n", t->command);
            fprintf(log, "         Reason:  Not found in map_command() - test table is out of sync with the backend\n\n");
        }
        return 0;
    }

    char* result = write_to_port(verified_port, header, t->payload, t->payload_length);
    int ok = !is_error_result(result);

    if (!ok) {
        printf("[FAIL] %-32s %s\n", t->test_name, result ? result : "(no response)");
        if (log) {
            fprintf(log, "[FAIL] %s\n", t->test_name);
            fprintf(log, "         Command: %s  (header 0x%04X)\n", t->command, header);
            fprintf(log, "         Reason:  %s\n\n", result ? result : "No response received from device");
        }
    } else {
        printf("[PASS] %-32s\n", t->test_name);
    }
    if (result) free(result);
    return ok;
}

int main(void) {
    printf("==== OSCAR USB Regression Test Suite ====\n\n");

    printf("Searching for command port...\n");
    if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
        printf("ERROR: No device detected. Aborting regression run.\n");
        return 1;
    }
    port_verified = 1;
    printf("Command port verified: %s\n\n", verified_port);

    printf("Some tests command the motors directly; others reset stored calibration.\n");
    int run_motor_tests       = ask_yes_no("Run motor-command tests? Only say yes with props off / motor restrained");
    int run_destructive_tests = ask_yes_no("Run the calibration-reset test? This overwrites stored calibration");
    printf("\n");

    /* Timestamped log file so repeated runs don't clobber each other. */
    time_t now = time(NULL);
    struct tm* tinfo = localtime(&now);
    char log_filename[64];
    strftime(log_filename, sizeof(log_filename), "regression_log_%Y%m%d_%H%M%S.txt", tinfo);
    FILE* log = fopen(log_filename, "w");
    if (!log) printf("Warning: could not open log file, continuing without file logging\n");

    if (log) {
        char timebuf[32];
        strftime(timebuf, sizeof(timebuf), "%Y-%m-%d %H:%M:%S", tinfo);
        fprintf(log, "OSCAR USB Regression Test Log\n");
        fprintf(log, "Run at: %s\n", timebuf);
        fprintf(log, "Command port: %s\n\n", verified_port);
    }

    int total = 0, passed = 0, skipped = 0;
    int num_tests = (int)(sizeof(g_tests) / sizeof(g_tests[0]));

    for (int i = 0; i < num_tests; i++) {
        const TestCase* t = &g_tests[i];

        if (t->category == CAT_MOTOR && !run_motor_tests) {
            printf("[SKIP] %-32s (motor test skipped)\n", t->test_name);
            skipped++;
            continue;
        }
        if (t->category == CAT_DESTRUCTIVE && !run_destructive_tests) {
            printf("[SKIP] %-32s (destructive test skipped)\n", t->test_name);
            skipped++;
            continue;
        }
        if (t->category == CAT_LAST) {
            continue;
        }

        total++;
        unsigned short header = map_command(t->command);
        if (header == 0xFFFF) {
            printf("[FAIL] %-32s Unknown command in map_command()\n", t->test_name);
            if (log) {
                fprintf(log, "[FAIL] %s\n", t->test_name);
                fprintf(log, "         Command: %s\n", t->command);
                fprintf(log, "         Reason:  Not found in map_command() - test table is out of sync with the backend\n\n");
            }
            continue;
        }

        char* result = write_to_port(verified_port, header, t->payload, t->payload_length);

        if (is_error_result(result)) {
            printf("[FAIL] %-32s %s\n", t->test_name, result ? result : "(no response)");
            if (log) {
                fprintf(log, "[FAIL] %s\n", t->test_name);
                fprintf(log, "         Command: %s  (header 0x%04X)\n", t->command, header);
                fprintf(log, "         Reason:  %s\n\n", result ? result : "No response received from device");
            }
        } else {
            printf("[PASS] %-32s\n", t->test_name);
            passed++;
        }

        if (result) free(result);
    }

    /* Quaternion streaming gets its own routine — see run_quat_streaming_test() for why. */
    total++;
    if (run_quat_streaming_test(log)) passed++;
    total++;
    if (run_receiver_streaming_test(log)) passed++;
    total++;
    if(run_erpm_streaming_test(log)) passed++;
    total++;
    if (run_flight_logs_streaming_test(log)) passed++;

    /* Tests that must run after the streams (they'd destroy the data being streamed) */
    for (int i = 0; i < num_tests; i++) {
        if (g_tests[i].category != CAT_LAST) continue;
        total++;
        passed += run_table_test(&g_tests[i], log);
    }

    printf("\n==== Results: %d / %d tests passed", passed, total);
    if (skipped > 0) printf(" (%d skipped)", skipped);
    printf(" ====\n");

    if (log) {
        fprintf(log, "==== Results: %d / %d tests passed", passed, total);
        if (skipped > 0) fprintf(log, " (%d skipped)", skipped);
        fprintf(log, " ====\n");
        fclose(log);
        if (total - passed > 0) printf("Failure details written to %s\n", log_filename);
    }

    return (passed == total) ? 0 : 1;
}

#pragma endregion
