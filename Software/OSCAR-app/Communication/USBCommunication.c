/*C backend for OSCAR. This controls communication with USB ports.
    It is designed to work similar to an API so that the frontend
    can call functions to populate and update values*/
//To compile: gcc -o test.exe USBCommunication.c -lserialport -lsetupapi

/*Dummy library needed to make USB easier with custom implementation.
Provides the sp functions and configurations functions. */
#include <libserialport.h>

/*Standard C librarys*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stdint.h>

/*Windows create thread*/
#include <windows.h>

#define READ_BUFFER_SIZE 1024
//#define COM_PORT "COM3"
#define BAUD_RATE 115200
#define START_BITS 1
#define STOP_BITS 1
#define DATA_BITS 8

#define MAX_RETRIES 3
#define FW_CRC_ERROR 0xFFFE

#define STREAM_STOP_COMMAND 0x8501


#pragma region VariablesAndDeclarations

//Regular Command Port
static char verified_port[64] = {0};
static int port_verified = 0;
static const char* NO_COM_PORT = "{ \"ERROR\": \"No device detected. Consider reconnecting device\" }";

//Streaming Port
static char stream_port[64] = {0};
static int stream_port_verified = 0;
static HANDLE stream_thread_handle = NULL;
static volatile int stream_running = 0;
static unsigned short stream_header = 0;
static struct sp_port* stream_port_handle = NULL;
static HANDLE stream_port_mutex = NULL;
static volatile int stream_in_loop = 0;

//To handle pushing streaming data
#define STREAM_QUEUE_SIZE 64
static char* stream_queue[STREAM_QUEUE_SIZE];
static volatile int stream_queue_head = 0;
static volatile int stream_queue_tail = 0;
static HANDLE stream_queue_mutex = NULL;

/*Node-API section. -------------------------------------------------------------------------
    Comment out when testing with just C code.
    The Node-API stuff only works with Node.js and Electron and
    the C compiler does not understand it*/  

//Function prototypes go here so they can be referenced by the napi_value calls
char* populateAll(const char* command);
char* updateValue(const char* command, const char *payload);
int send_stop_command(struct sp_port* port);
int startStreaming(const char* command);
void stream_queue_push(const char* json);
char* getNextStreamPacket();

int stopStreaming();

#pragma endregion


#pragma region Node-API

//C interface for Node-API. Allows C code to create JS values/functions
#include <node_api.h> 


/**
    Function wrapper for populateAll().
        Converts C types to be compatible with Javascript 
        types and vis versa. When calling function in JS
        to populate an entire page, this function is what
        will be called.
*/
napi_value PopulateAll(napi_env env, napi_callback_info info){
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    //Read JS string
    size_t str_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &str_size);
    char* command = (char*)malloc(str_size + 1);
    if(!command) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }
    napi_get_value_string_utf8(env, args[0], command, str_size + 1, &str_size);

    char* result = populateAll(command);

    if(result == NULL){
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    napi_value return_val;
    napi_create_string_utf8(env, result, NAPI_AUTO_LENGTH, &return_val);

    free(command);
    free(result);
    return return_val;
}

napi_value UpdateValue(napi_env env, napi_callback_info info){
    size_t argc = 2;
    napi_value args[2];

    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    if (argc < 2) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    //Read command string
    size_t command_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &command_size);

    char* command = (char*)malloc(command_size + 1);
    if (!command) {
        napi_value null_val;
        napi_get_null(env, &null_val);
        return null_val;
    }

    napi_get_value_string_utf8(env, args[0], command, command_size + 1, &command_size);

    // Read payload string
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

    // Call C function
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

napi_value StartStreaming(napi_env env, napi_callback_info info){
    size_t argc = 1;
    napi_value args[1];
    napi_get_cb_info(env, info, &argc, args, NULL, NULL);

    if(argc < 1){
        napi_value false_val;
        napi_get_boolean(env, false, &false_val);
        return false_val;
    }

    //Read command string from JS
    size_t str_size;
    napi_get_value_string_utf8(env, args[0], NULL, 0, &str_size);
    char* command = (char*)malloc(str_size + 1);
    if(!command){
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

napi_value StopStreaming(napi_env env, napi_callback_info info){
    int success = stopStreaming();

    napi_value return_val;
    napi_get_boolean(env, success != 0, &return_val);
    return return_val;
}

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
    Function that initializes a bunch of napi_value
        information so that functions can be called
        from JS
*/
napi_value Init(napi_env env, napi_value exports){

    napi_property_descriptor desc[] = {
        { "populateAll", 0, PopulateAll, 0, 0, 0, napi_default, 0 },
        { "updateValue", 0, UpdateValue, 0, 0, 0, napi_default, 0 },
        { "startStreaming", 0, StartStreaming, 0, 0, 0, napi_default, 0},
        { "stopStreaming", 0, StopStreaming, 0, 0, 0, napi_default, 0},
        { "getNextStreamPacket", 0, GetNextStreamPacket, 0, 0, 0, napi_default, 0}
    };

    napi_define_properties(env, exports, 5, desc);

    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)

#pragma endregion


#pragma region HelperFunctions
/*C to USB communication section ------------------------------------------------------------*/

/**
    This function maps commands to their hex value
        Leave this function at the top since it 
        will be expanding
*/
unsigned short map_command(const char* command){
    //Testing Connection
    if(strcmp(command, "GetConnection") == 0) return 0x8000;

    //Power & Battery Page Values
    if(strcmp(command, "VoltMeterSource") == 0) return 0x8001;
    if(strcmp(command, "CurrentMeterSource") == 0) return 0x8002;
    if(strcmp(command, "MinCellVoltage") == 0) return 0x8003;
    if(strcmp(command, "WarningCellVoltage") == 0) return 0x8004;
    if(strcmp(command, "BatteryCapacity") == 0) return 0x8005;
    if(strcmp(command, "VoltageCalibrationOffset") == 0) return 0x8006;
    if(strcmp(command, "CurrentScale") == 0) return 0x8007;
    if(strcmp(command, "CurrentOffset") == 0) return 0x8008;
    
    //Initial Page Values for Power & Battery Page
    if(strcmp(command, "GetInitialValuesVolt") == 0) return 0x8009;

    //Power & Battery Power State Info:
    if(strcmp(command, "GetPowerStateConnection") == 0) return 0x800A;
    if(strcmp(command, "GetPowerStateBatVolt") == 0) return 0x800B;
    if(strcmp(command, "GetPowerStatemAhUsed") == 0) return 0x800C;
    if(strcmp(command, "GetPowerStateCurrentDraw") == 0) return 0x800D;

    //IMU & Mag Info (Gyroscope) (Setup & Ports Page)
    if(strcmp(command, "GetSetupPortPageData") == 0) return 0x8100;
    if(strcmp(command, "GetAccelCal") == 0) return 0x8101;
    if(strcmp(command, "GetGyroCal") == 0) return 0x8102;
    if(strcmp(command, "GetMagCal") == 0) return 0x8103;
    if(strcmp(command, "GetResetCalToDefault") == 0) return 0x8104;

    //Configuration Page Commands
    //Populate configuration page
    if(strcmp(command, "GetConfigPageData") == 0) return 0x8200;

    //All these includes in get page data. Only need the ones we will
        //be calling updates for. The rest will be removed after talking 
        //with FW abouot what they actaully want to be able to be updated
    if(strcmp(command, "GetGyroUpdateFreq") == 0) return 0x8201;
    if(strcmp(command, "GetPIDLoopUpdateFreq") == 0) return 0x8202;
    if(strcmp(command, "GetAccelEnable") == 0) return 0x8203;
    if(strcmp(command, "GetBarometerEnable") == 0) return 0x8204;
    if(strcmp(command, "GetMagEnable") == 0) return 0x8205;
    if(strcmp(command, "GetRollDeg") == 0) return 0x8206;
    if(strcmp(command, "GetPitchDeg") == 0) return 0x8207;
    if(strcmp(command, "GetYawDeg") == 0) return 0x8208;
    if(strcmp(command, "GetMagAlign") == 0) return 0x8209;

    //PID Page
    //No populate whole page yet. Need to talk to FW about it

    //Motor Features
    if(strcmp(command, "GetMotorPage") == 0) return 0x8400;
    if(strcmp(command, "GetDShotSpeed") == 0) return 0x8401;
    if(strcmp(command, "SetMotorStop") == 0) return 0x8402;
    if(strcmp(command, "ReleaseMotorStop") == 0) return 0x8403;
    if(strcmp(command, "SetUARTTelemetryLineEnabled") == 0) return 0x8404;
    if(strcmp(command, "SetUARTTelemetryLineDisabled") == 0) return 0x8405;
    if(strcmp(command, "SetMotorIdle") == 0) return 0x840E;

    //Motor Direction
    if(strcmp(command, "SetMotorsRevered") == 0) return 0x8406;
    if(strcmp(command, "SetMotorsDefault") == 0) return 0x8407;

    //Motor Outputs
    if(strcmp(command, "SetMotorOneThrottle") == 0) return 0x8408;
    if(strcmp(command, "SetMotorTwoThrottle") == 0) return 0x8409;
    if(strcmp(command, "SetMotorThreeThrottle") == 0) return 0x840A;
    if(strcmp(command, "SetMotorFourThrottle") == 0) return 0x840B;
    if(strcmp(command, "SetMotorThrottleMaster") == 0) return 0x840F;

    //Motor Control
    if(strcmp(command, "SetMotorControlEnable") == 0) return 0x840C;
    if(strcmp(command, "SetMotorControlDisable") == 0) return 0x840D;



    //Streaming Commands
    if(strcmp(command, "StartStreamingQuaternionData") == 0) return 0x8500;
    if(strcmp(command, "StopStreamingQuaternionData") == 0) return 0x8501;

    return 0xFFFF;  //unknown value
}


/**
    Helper function for error handling. This example was taken from the libserialport
        git repository. Used for error handling
*/
int check(enum sp_return result){
	//For this example we'll just exit on any error by calling abort().
	char *error_message;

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

/**
    Calculates the CRC
*/
uint16_t CRC_crc16_ccitt(uint8_t* data, uint16_t length)
{
    uint16_t crc = 0xFFFFu;
    uint16_t poly = 0x1021u; // Standard CCITT polynomial
    uint16_t i = 0u; //looping variable
    uint8_t j = 0u; //looping variable

    for (i = 0; i < length; i++)
    {
        crc ^= (data[i] << 8); // XOR with the current byte

        for (j = 0; j < 8; j++)
        {
            if (crc & 0x8000)
            {
                crc = (crc << 1) ^ poly;
            }
            else
            {
                crc <<= 1;

            }
        }
    }

    return crc;
}


/**
    Function helper for error detection JSON alert
*/
static int is_error_result(const char* result) {
    if (result == NULL) return 1;
    if (strstr(result, "\"ERROR\"") != NULL) return 1;
    return 0;
}

#pragma endregion


#pragma region DirectPortInteraction

/**
    Function that should check all COM ports in use on the machine and try to handshake
        with them all until it handshakes with the one that provides the proper response.
        That port is then set at the verified_port that will be used by other functions
        when requesing/updating information.
*/
int find_com_port(unsigned short handshake_header,
                  unsigned short expected_ack,
                  char *out_port_name,
                  size_t max_len,
                  const char* skip_port){
    struct sp_port **port_list;

    if (sp_list_ports(&port_list) != SP_OK) {
        printf("Failed to list ports\n");
        return 0;
    }

    for (int i = 0; port_list[i] != NULL; i++) {

        struct sp_port *port = port_list[i];
        const char *port_name = sp_get_port_name(port);

        if(skip_port && strcmp(port_name, skip_port) == 0){
            printf("Skipping %s\n", port_name);
            continue;
        }

        printf("Testing %s...\n", port_name);

        // Open
        if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK)
            continue;

        // Configure
        sp_set_baudrate(port, BAUD_RATE);
        sp_set_bits(port, DATA_BITS);
        sp_set_parity(port, SP_PARITY_NONE);
        sp_set_stopbits(port, STOP_BITS);

        // Build handshake packet
        unsigned char packet[8];
        int index = 0;

        packet[index++] = (handshake_header >> 8) & 0xFF;
        packet[index++] = handshake_header & 0xFF;

        //length = payload length + 2 (CRC)
        //uint8_t length = (uint8_t)(0 + 2);
        uint32_t length = 2;
        packet[index++] = (length >> 24) & 0xFF;
        packet[index++] = (length >> 16) & 0xFF;
        packet[index++] = (length >> 8)  & 0xFF;
        packet[index++] = length & 0xFF;

        //Adding CRC to packet
        uint16_t crc = CRC_crc16_ccitt(packet, index);
        packet[index++] = (crc >> 8) & 0xFF;
        packet[index++] = crc & 0xFF;

        // Flush buffers first
        sp_flush(port, SP_BUF_INPUT);
        sp_flush(port, SP_BUF_OUTPUT);

        // Send handshake
        int written = sp_blocking_write(port, packet, index, 500);
        if (written < 0) {
            sp_close(port);
            continue;
        }

        // Read response
        unsigned char response[64];

        int bytes_read = sp_blocking_read(port, response, 6, 1000);
        if(bytes_read != 6){
            printf("Failed to read header/length\n");
            sp_close(port);
            continue;
        }

        //Parse payload and CRC length
        uint32_t payload_crc_length = ((uint32_t)response[2] << 24) |
            ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] << 8)  |
            (uint32_t)response[5];

        //int bytes_read = sp_blocking_read(port, response, sizeof(response), 1000);
        //Read the remaining bytes
        int remaining_bytes = payload_crc_length;
        int offset = 6;
        while(remaining_bytes > 0){
            int n = sp_blocking_read(port, response + offset, remaining_bytes, 1000);
            if (n <= 0){
                printf("Failed to read remaining bytes\n");
                sp_close(port);
                continue;
            }
            offset += n;
            remaining_bytes -= n;
        }

        bytes_read = offset;

        printf("Handshake raw bytes (%d):\n", bytes_read);
        for(int i = 0; i < bytes_read; i++){
            printf("%02X ", response[i]);
        }
        printf("\n");

        //Validate length stuff
        uint32_t response_length = ((uint32_t)response[2] << 24) |
            ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] << 8)  |
            (uint32_t)response[5];
        int expected_length = 2 + 4 + (int)response_length;

        if(bytes_read != expected_length){
            printf("Packet size is not expected length\n");
            continue;
        }

        if (bytes_read >= 8) {
            printf("Bytes Read %d\n", bytes_read);

            uint16_t received_crc =
                (response[bytes_read - 2] << 8) |
                response[bytes_read - 1];

            uint16_t computed_crc =
                CRC_crc16_ccitt(response, bytes_read - 2);

            if (received_crc != computed_crc) {
                printf("Handshake CRC failed\n");
                printf("CRC mismatch! Expected %04X, got %04X\n", computed_crc, received_crc);
                sp_close(port);
                continue;
            }else{
                printf("Valid handshake CRC\n");
            }
        }

        if (bytes_read >= 2) {

            unsigned short response_header =
                (response[0] << 8) | response[1];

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


/**
    Function that writes to port. Will be called by another 
        function that is called from JS files. 

*/
char* write_to_port(const char *port_name, unsigned short header,
                    const unsigned char *payload, int payload_length){

    struct sp_port *port;
    char* json_string_heap = NULL;

    unsigned char response[4096];
    int bytes_read = 0;
    int success = 0;

    if(sp_get_port_by_name(port_name, &port) != SP_OK){
        printf("Failed to get port name\n");
        return strdup(NO_COM_PORT);
    }

    if(sp_open(port, SP_MODE_READ_WRITE) != SP_OK){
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

    for(int attempt = 0; attempt < MAX_RETRIES; attempt++){

        printf("Attempt %d...\n", attempt + 1);

        memset(response, 0, sizeof(response));
        bytes_read = 0;

        // Use SP_BUF_BOTH and check return value
        if(sp_flush(port, SP_BUF_BOTH) != SP_OK){
            printf("Flush failed on attempt %d — closing and reopening port\n", attempt + 1);
            sp_close(port);
            sp_free_port(port);

            // Re-acquire and reopen the port fresh
            if(sp_get_port_by_name(port_name, &port) != SP_OK){
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            }
            if(sp_open(port, SP_MODE_READ_WRITE) != SP_OK){
                sp_free_port(port);
                return strdup("{ \"ERROR\": \"Communication failed\" }");
            }
            check(sp_set_baudrate(port, BAUD_RATE));
            check(sp_set_bits(port, DATA_BITS));
            check(sp_set_parity(port, SP_PARITY_NONE));
            check(sp_set_stopbits(port, STOP_BITS));
        }

        // Build packet
        unsigned char packet[4096];
        int index = 0;

        packet[index++] = (header >> 8) & 0xFF;
        packet[index++] = header & 0xFF;

        //length = payload length + 2 (CRC)
        uint32_t length = (uint32_t)(payload_length + 2);
        packet[index++] = (length >> 24) & 0xFF;
        packet[index++] = (length >> 16) & 0xFF;
        packet[index++] = (length >> 8)  & 0xFF;
        packet[index++] = length & 0xFF;

        if(payload && payload_length > 0){
            memcpy(&packet[index], payload, payload_length);
            index += payload_length;
        }

        uint16_t crc = CRC_crc16_ccitt(packet, index);
        packet[index++] = (crc >> 8) & 0xFF;
        packet[index++] = crc & 0xFF;

        int bytes_written = sp_blocking_write(port, packet, index, 1000);
        printf("bytes_written=%d index=%d\n", bytes_written, index);

        if (bytes_written < 0) {
            char* err = sp_last_error_message();
            printf("Write error: %s\n", err);
            sp_free_error_message(err);
            continue;
        }

        if (bytes_written != index) {
            printf("Write short - Retrying\n");
            continue;
        }

        //Read the irst 6 bytes first (header + length)
        bytes_read = sp_blocking_read(port, response, 6, 1000);
        if(bytes_read != 6){
            printf("Failed to read header/length (got %d bytes, waiting=%d) - Retrying\n", 
                bytes_read, sp_input_waiting(port));
            continue;
        }

        //Parse payload and CRC length
        uint32_t payload_crc_length = ((uint32_t)response[2] << 24) |
            ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] << 8)  |
            (uint32_t)response[5];

        //Read the remaining bytes
        int remaining_bytes = payload_crc_length;
        int offset = 6;
        while(remaining_bytes > 0){
            int n = sp_blocking_read(port, response + offset, remaining_bytes, 1000);
            if (n <= 0){
                printf("Failed to read remaining bytes\n");
                continue;
            }
            offset += n;
            remaining_bytes -= n;
        }

        bytes_read = offset;
        //bytes_read = sp_blocking_read(port, response, sizeof(response), 2000);

        printf("Raw bytes received (%d):\n", bytes_read);
        for(int i = 0; i < bytes_read; i++){
            printf("%02X ", response[i]);
        }
        printf("\n");

        if(bytes_read < 8){
            printf("Packet too small - Retrying\n");
            continue;
        }

        //Validate length stuff
        uint32_t response_length = ((uint32_t)response[2] << 24) |
            ((uint32_t)response[3] << 16) |
            ((uint32_t)response[4] << 8)  |
            (uint32_t)response[5];
        int expected_length = 2 + 4 + (int)response_length;

        if(bytes_read != expected_length){
            printf("Packet size is not expected length - Retrying\n");
            continue;
        }

        uint16_t received_crc =
            (response[bytes_read - 2] << 8) |
             response[bytes_read - 1];

        uint16_t computed_crc =
            CRC_crc16_ccitt(response, bytes_read - 2);

        if(received_crc != computed_crc){
            printf("CRC mismatch - Retrying (%04X vs %04X)\n",
                   computed_crc, received_crc);
            continue;
        }

        unsigned short response_header =
            (response[0] << 8) | response[1];

        if(response_header == 0xFFFE){
            printf("FW CRC ERROR - Retrying\n");
            continue;
        }

        if ((response_header & 0xF000) != 0x5000) {
            printf("Unexpected header - Retrying\n");
            continue;
        }

        printf("Valid response received\n");
        success = 1;
        break;
    }

    if(!success){
        printf("All retries failed\n");
        sp_close(port);
        sp_free_port(port);
        return strdup("{ \"ERROR\": \"Communication failed\" }");
    }

    // Process response AFTER success
    printf("Received %d bytes\n", bytes_read);

    if (bytes_read > 8) {

        int json_length = bytes_read - 8;

        json_string_heap = (char*)malloc(json_length + 1);
        if(!json_string_heap){
            sp_close(port);
            sp_free_port(port);
            return NULL;
        }

        memcpy(json_string_heap, &response[6], json_length);
        json_string_heap[json_length] = '\0';

        printf("JSON Response:\n%s\n", json_string_heap);
    }

    sp_close(port);
    sp_free_port(port);

    return json_string_heap;
}


/**
    Function to handle streaming on a separate thread.
    Only READS from the stream port — commands go through verified_port.

    This thread ONLY reads from the stream port. All start/stop commands
        are triggered by the main COM port 
*/
DWORD WINAPI stream_thread(LPVOID arg) {

    struct sp_port *port;

    //Get reference to stream port
    if (sp_get_port_by_name(stream_port, &port) != SP_OK) {
        printf("Failed to get stream port\n");
        return 1;
    }

    //open stream port
    if (sp_open(port, SP_MODE_READ_WRITE) != SP_OK) {
        printf("Failed to open stream port\n");
        return 1;
    }

    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));
    sp_flush(port, SP_BUF_BOTH);

    // Store handle so stopStreaming() can use it. Uses mutex to protect
        //against dumb race conditions
    WaitForSingleObject(stream_port_mutex, INFINITE);
    stream_port_handle = port;
    ReleaseMutex(stream_port_mutex);

    //We sent the command through the regular COM port so data should
        //be streaming on the streaming port

    unsigned char ack_buf[256];

    //Read the first 6 bytes (header + length)
    int ack_read = sp_blocking_read(port, ack_buf, 6, 2000);
    if (ack_read != 6) {
        printf("[STREAM] Failed to read start ack header\n");
        sp_close(port);
        sp_free_port(port);
        return 1;
    }

    //Parse payload+CRC
    uint32_t ack_payload_len = ((uint32_t)ack_buf[2] << 24) |
                               ((uint32_t)ack_buf[3] << 16) |
                               ((uint32_t)ack_buf[4] << 8)  |
                                (uint32_t)ack_buf[5];

    //Read remaining payload + CRC bytes
    int ack_remaining = (int)ack_payload_len;
    int ack_offset = 6;
    while (ack_remaining > 0) {
        int n = sp_blocking_read(port, ack_buf + ack_offset, ack_remaining, 1000);
        if (n <= 0) break;
        ack_offset += n;
        ack_remaining -= n;
    }

    //Extract and valid response header
    unsigned short ack_header = (ack_buf[0] << 8) | ack_buf[1];
    if ((ack_header & 0xF000) != 0x2000) {
        printf("[STREAM] Unexpected ack header: %02X\n", ack_header);
        sp_close(port);
        sp_free_port(port);
        return 1;
    }

    int ack_json_len = ack_offset - 8;
    if (ack_json_len > 0) {

        //print json and forwar json
        char ack_json[256];
        memcpy(ack_json, &ack_buf[6], ack_json_len);
        ack_json[ack_json_len] = '\0';
        printf("[STREAM] Start ack: %s\n", ack_json);
        stream_queue_push(ack_json);
    }

    //Signal to startStreaming() that we are entering the data loop
    stream_in_loop = 1;


    // Data loop: read 0x2000 quaternion packets from stream port
    unsigned char buffer[1024];

    while (stream_running) {

        //Read header + length
        int header_read = sp_blocking_read(port, buffer, 6, 500);
        if (header_read < 0) {
            printf("[STREAM] Read error\n");    //Serial port error like disconnect
            break;
        }
        if (header_read == 0) continue;
        if (header_read != 6) {
            printf("[STREAM] Partial header: %d bytes\n", header_read); //Imcomplete header
            continue;
        }

        unsigned short data_header = (buffer[0] << 8) | buffer[1];

        if (data_header == 0x5501) {
            printf("[STREAM] Stop ack received (0x5501)\n");
            break;
        }
        //Checking for valid response packet
        if ((data_header & 0xF000) != 0x2000) {
            printf("[STREAM] Unexpected data header: %02X\n", data_header);
            continue;
        }

        //Parse payload+CRC
        uint32_t payload_crc_len = ((uint32_t)buffer[2] << 24) |
                                   ((uint32_t)buffer[3] << 16) |
                                   ((uint32_t)buffer[4] << 8)  |
                                    (uint32_t)buffer[5];

        //Ignore incorrect packets
        if (payload_crc_len < 2 || payload_crc_len > sizeof(buffer) - 6) {
            printf("[STREAM] Invalid payload length: %u\n", payload_crc_len);
            continue;
        }

        //Read remaining payload + CRC
        int remaining = (int)payload_crc_len;
        int offset = 6;
        while (remaining > 0) {
            int n = sp_blocking_read(port, buffer + offset, remaining, 500);
            if (n <= 0) break;
            offset += n;
            remaining -= n;
        }

        int total_bytes = offset;

        //Validate CRC
        uint16_t received_crc = (buffer[total_bytes - 2] << 8) | buffer[total_bytes - 1];
        uint16_t computed_crc = CRC_crc16_ccitt(buffer, total_bytes - 2);
        if (received_crc != computed_crc) {
            printf("[STREAM] CRC mismatch — received: %04X computed: %04X\n",
                   received_crc, computed_crc);
            continue;
        }

        //Print JSON to terminal
        int json_len = total_bytes - 8;
        if (json_len > 0) {
            char json_buf[1024];
            memcpy(json_buf, &buffer[6], json_len);
            json_buf[json_len] = '\0';
            printf("%s\n", json_buf);
            stream_queue_push(json_buf);
        }
    }

    // Clear shared handle before closing
    WaitForSingleObject(stream_port_mutex, INFINITE);
    stream_port_handle = NULL;
    ReleaseMutex(stream_port_mutex);

    sp_close(port);
    sp_free_port(port);

    return 0;
}

#pragma endregion


#pragma region WrappedFunctions

/**
    Function to handling pushing the streamed data
        to JS
*/
void stream_queue_push(const char* json){
    WaitForSingleObject(stream_queue_mutex, INFINITE);
    int next_head = (stream_queue_head + 1) % STREAM_QUEUE_SIZE;
    if (next_head != stream_queue_tail) {  // not full
        stream_queue[stream_queue_head] = strdup(json);
        stream_queue_head = next_head;
    }
    ReleaseMutex(stream_queue_mutex);
}

/**
    Function called from JS to get the next packet.
*/
char* getNextStreamPacket(){
    WaitForSingleObject(stream_queue_mutex, INFINITE);
    if (stream_queue_head == stream_queue_tail) {
        ReleaseMutex(stream_queue_mutex);
        return NULL;  // empty
    }
    char* json = stream_queue[stream_queue_tail];
    stream_queue_tail = (stream_queue_tail + 1) % STREAM_QUEUE_SIZE;
    ReleaseMutex(stream_queue_mutex);
    return json;
}

/**
    Function to start streaming.
    Sends start command via verified_port (command port).
    Finds the stream port separately via its own handshake.
*/
int startStreaming(const char* command) {

    unsigned short header = map_command(command);
    if (header == 0xFFFF) {
        printf("Invalid header in startStreaming\n");
        return 0;
    }
    if (stream_running) {
        printf("Stream already running\n");
        return 1;
    }

    stream_header = header;


     // Verify stream port. This will be where the data is streamed
    if (!stream_port_verified) {
        if (!find_com_port(0x4000, 0x2000, stream_port, sizeof(stream_port), verified_port)) {
            printf("Stream port verification failed in startStreaming\n");
            return 0;
        }
        stream_port_verified = 1;
        printf("Stream port verified: %s\n", stream_port);
    }

    // Make sure command port is verified first
    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Command port verification failed in startStreaming\n");
            return 0;
        }
        port_verified = 1;
        printf("Command port verified: %s\n", verified_port);
    }


    // Send start streaming command via the command port
    char* result = write_to_port(verified_port, header, NULL, 0);
    if (is_error_result(result)) {
        printf("Failed to send start streaming command\n");
        free(result);
        return 0;
    }
    free(result);

    // Create mutex and launch thread. Thread will listen on stream_port
    stream_port_mutex = CreateMutex(NULL, FALSE, NULL);
    stream_queue_mutex = CreateMutex(NULL, FALSE, NULL);
    if (stream_port_mutex == NULL) {
        printf("Failed to create mutex\n");
        return 0;
    }

    //Start the streaming thread. This will open the port and begin reading from it
    stream_running = 1;
    stream_in_loop = 0;
    stream_thread_handle = CreateThread(NULL, 0, stream_thread, NULL, 0, NULL);
    if (stream_thread_handle == NULL) {
        printf("Failed to create stream thread\n");
        stream_running = 0;
        return 0;
    }

    // Wait until thread is in the data loop before returning
    while (1) {
        WaitForSingleObject(stream_port_mutex, INFINITE);
        struct sp_port* h = stream_port_handle;
        ReleaseMutex(stream_port_mutex);
        if (h != NULL && stream_in_loop) break;
        Sleep(10);
    }

    return 1;
}

/**
    Function to stop streaming.
    Sends stop command via verified_port (command port).
    Thread handles reading the stop ack from stream_port.
*/
int stopStreaming() {
    if (!stream_running) {
        printf("Stream is not running\n");
        return 1;
    }

    // Send stop command via command port
    char* result = write_to_port(verified_port, STREAM_STOP_COMMAND, NULL, 0);
    if (is_error_result(result)) {
        printf("Warning: Failed to send stop streaming command\n");
    }
    if (result) free(result);

    //Signal stream_thread to exit
    stream_running = 0;
    stream_in_loop = 0;

    //Wait for stream thread to fully exit before cleaning up handles
    WaitForSingleObject(stream_thread_handle, INFINITE);
    CloseHandle(stream_thread_handle);
    stream_thread_handle = NULL;

    CloseHandle(stream_port_mutex);
    stream_port_mutex = NULL;

    CloseHandle(stream_queue_mutex);
    stream_queue_mutex = NULL;

    return 1;
}


/**
    Function that populates an entire page. 
        maps the header to its hex value, verifies it
        then returns the value of write_to_port with 
        the given values.
*/
char* populateAll(const char* command){
    unsigned short header = map_command(command);

    if(header == 0xFFFF){
        printf("Invalid Header value in populateAll()\n");
        return strdup(NO_COM_PORT);
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Port verification failed inside populateAll().\n");
            return strdup(NO_COM_PORT);
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
    }

    char* result = write_to_port(verified_port, header, NULL, 0);

    if (is_error_result(result)) {
        printf("Communication failed — resetting port verification\n");
        port_verified = 0;
        verified_port[0] = '\0';
        if (result == NULL) return strdup(NO_COM_PORT);
    }

    return result;
}

/**
    Function that updates a single value on a page. 
        maps the header to its hex value, verifies it
        then returns the value of write_to_port with 
        the given values.
*/
char* updateValue(const char* command, const char *payload){
    unsigned short header = map_command(command);

    if(header == 0xFFFF){
        printf("Invalid header value in updateValue\n");
        return strdup(NO_COM_PORT);
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port), NULL)) {
            printf("Port verification failed inside updateValue().\n");
            return strdup(NO_COM_PORT);
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
    }

    char* result = write_to_port(verified_port, header, (const unsigned char*)payload, strlen(payload));

    if (is_error_result(result)) {
        printf("Communication failed — resetting port verification\n");
        port_verified = 0;
        verified_port[0] = '\0';
        if (result == NULL) return strdup(NO_COM_PORT);
    }

    return result;
}


#pragma endregion


#pragma region Main
/*Need main function for testing. Do not think will use main function in 
    desktop application though because I will want everything triggered
    by the JS interactions */
int main() {

    printf("---- OSCAR USB Backend TestS ----\n\n");

    /*VERIFY COM PORT (Handshake Test) */
    printf("Searching for device...\n");
    if (!find_com_port(
            0x8000,        // Handshake header (GetConnection)
            0x5000,        // Expected ACK from firmware
            verified_port,
            sizeof(verified_port),
            NULL)) 
    {
        printf("Device not found.\n");
        return 1;
    }
    port_verified = 1;
    printf("Verified device on port: %s\n\n", verified_port);

    // /*TEST populateAll()*/
    // printf("Testing populateAll(\"GetMotorPage\")...\n");
    // char* populate_response = populateAll("GetMotorPage");
    // if (populate_response == NULL) {
    //     printf("populateAll failed.\n");
    // } else {
    //     printf("populateAll Success:\n%s\n\n", populate_response);
    //     free(populate_response);
    // }

    // /* TEST updateValue()  */
    // printf("Testing updateValue(\"SetMotorControlDisable\", \"3\")...\n");
    // char* update_response = updateValue("SetMotorControlDisable", "0");
    // if (update_response == NULL) {
    //     printf("updateValue failed.\n");
    // } else {
    //     printf("updateValue Success:\n%s\n\n", update_response);
    //     free(update_response);
    // }

    /* TEST streaming data*/
    startStreaming("StartStreamingQuaternionData");


    /*TEST populateAll()*/
    printf("Testing populateAll(\"GetInitialValuesVolt\")...\n");
    char* populate_response = populateAll("GetInitialValuesVolt");
    if (populate_response == NULL) {
        printf("populateAll failed.\n");
    } else {
        printf("populateAll Success:\n%s\n\n", populate_response);
        free(populate_response);
    }

    // Let it stream for 2 seconds
    Sleep(2000);
    stopStreaming();
    printf("---- Test Complete ----\n");

    return 0;
}

#pragma endregion 