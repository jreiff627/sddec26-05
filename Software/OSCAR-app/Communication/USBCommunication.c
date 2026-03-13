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

/*Windows create thread*/
#include <windows.h>

#define READ_BUFFER_SIZE 1024
//#define COM_PORT "COM3"
#define BAUD_RATE 115200
#define START_BITS 1
#define STOP_BITS 1
#define DATA_BITS 8

static char verified_port[64] = {0};
static int port_verified = 0;
static const char* NO_COM_PORT = "{ \"ERROR\": \"No device detected. Consider reconnecting device\" }";

/*Node-API section. -------------------------------------------------------------------------
    Comment out when testing with just C code.
    The Node-API stuff only works with Node.js and Electron and
    the C compiler does not understand it*/  

//Function prototypes go here so they can be referenced by the napi_value calls
char* populateAll(const char* command);
char* updateValue(const char* command, const char *payload);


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

/**
    Function that initializes a bunch of napi_value
        information so that functions can be called
        from JS
*/
napi_value Init(napi_env env, napi_value exports){

    napi_property_descriptor desc[] = {
        { "populateAll", 0, PopulateAll, 0, 0, 0, napi_default, 0 },
        { "updateValue", 0, UpdateValue, 0, 0, 0, napi_default, 0 }
    };

    napi_define_properties(env, exports, 2, desc);

    return exports;
}

NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)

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
    
    if(strcmp(command, "GetInitialValuesVolt") == 0) return 0x8009;

    //Power & Battery Power State Info:
    if(strcmp(command, "GetPowerStateConnection") == 0) return 0x800A;
    if(strcmp(command, "GetPowerStateBatVolt") == 0) return 0x800B;
    if(strcmp(command, "GetPowerStatemAhUsed") == 0) return 0x800C;
    if(strcmp(command, "GetPowerStateCurrentDraw") == 0) return 0x800D;

    //IMU & Mag Info (Gyroscope)
    if(strcmp(command, "CallGyroCalibration") == 0) return 0x8018;
    if(strcmp(command, "CallAccelCalibration") == 0) return 0x8019;
    if(strcmp(command, "CallMagCalibration") == 0) return 0x801A;
    if(strcmp(command, "GyroPageData") == 0) return 0x801B;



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
    Function that should check all COM ports in use on the machine and try to handshake
        with them all until it handshakes with the one that provides the proper response.
        That port is then set at the verified_port that will be used by other functions
        when requesing/updating information.
*/
int find_com_port(unsigned short handshake_header,
                  unsigned short expected_ack,
                  char *out_port_name,
                  size_t max_len){
    struct sp_port **port_list;

    if (sp_list_ports(&port_list) != SP_OK) {
        printf("Failed to list ports\n");
        return 0;
    }

    for (int i = 0; port_list[i] != NULL; i++) {

        struct sp_port *port = port_list[i];
        const char *port_name = sp_get_port_name(port);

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
        unsigned char packet[2];
        packet[0] = (handshake_header >> 8) & 0xFF;
        packet[1] = handshake_header & 0xFF;

        // Flush buffers first
        sp_flush(port, SP_BUF_INPUT);
        sp_flush(port, SP_BUF_OUTPUT);

        // Send handshake
        int written = sp_blocking_write(port, packet, 2, 500);
        if (written < 0) {
            sp_close(port);
            continue;
        }

        // Read response
        unsigned char response[16];
        int bytes_read = sp_blocking_read(port, response, sizeof(response), 1000);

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


/* This function reads from a port. Most of the time
        our stuff is setup to only send us information
        as a response to what we send but if/when we setup
        receiving a constant stream of data for streaming
        or we that display that will show the orientation
        of the drone this code will probably be helpful
*/
int read_json_from_port(const char *port_name){
    struct sp_port *port;
    char buffer[READ_BUFFER_SIZE];
    char json_buffer[READ_BUFFER_SIZE * 2];
    int json_index = 0;

    //Open the port
    if (sp_get_port_by_name(port_name, &port) != SP_OK){
        printf("Failed to get port\n");
        return -1;
    }
    
    if(sp_open(port, SP_MODE_READ) != SP_OK){
        printf("Failed to open port\n");
        return -1;
    }

    //Configuring port
    sp_set_baudrate(port, BAUD_RATE);
    sp_set_bits(port, DATA_BITS);
    sp_set_parity(port, SP_PARITY_NONE);
    sp_set_stopbits(port, 1);

    printf("Listening on %s... \n", port_name);

    //read the data
    while(1){
        /* port: Pointer to a port structure. Cannot be NULL
        *  buffer: Stores bytes read, Cannot be NULL
        *  sizeof(buffer) - 1: Requested number of bytes to read
        *  0: How long before time out in ms. 0 means wait indefinitely
        *  returns number of bytes read on success or negative error code
        */
        int size = sp_blocking_read(port, buffer, sizeof(buffer) - 1, 0);

        /*Can use sp_input_waiting() to get the nu,ber of bytes
            waiting in the input buffer*/

        if(size > 0){
            for(int i = 0; i < size; i++){

                //Null-termination
                if(buffer[i] == '\0'){
                    json_buffer[json_index] = '\0';  //terminate string
                    printf("Full JSON received: \n%s\n", json_buffer);

                    goto cleanup;
                }

                if(json_index < sizeof(json_buffer) - 1){
                    json_buffer[json_index++] = buffer[i];
                }
            }
        }else if(size < 0){
            printf("Error Reading \n");
            break;
        }
    }

    cleanup:
        //closing port
        sp_close(port);
        sp_free_port(port);
        return 0;
}

/**
    Function that writes to port. Will be called by another 
        function that is called from JS files. 

*/
char* write_to_port(const char *port_name, unsigned short header, const unsigned char *payload, int payload_length){

    struct sp_port *port;
    char* json_string_heap = NULL; //allocated later

    //Get port
    if(sp_get_port_by_name(port_name, &port) != SP_OK){
        printf("Failed to get port name\n");
        return strdup(NO_COM_PORT);;
    }

    //Open for read + write
    if(sp_open(port, SP_MODE_READ_WRITE) != SP_OK){
        printf("Failed to open port\n");
        sp_free_port(port);
        return strdup(NO_COM_PORT);;
    }

    //configure
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));

    //Build handshake packet
    unsigned char packet[256];
    int index = 0;

    //header
    packet[index++] = (header >> 8) & 0xFF;
    packet[index++] = header & 0xFF;

    if(payload != NULL && payload_length > 0){
        memcpy(&packet[index], payload, payload_length);
        index += payload_length;
    }

    //send packet
    int bytes_written = sp_blocking_write(port, packet, index, 1000);

    if (bytes_written < 0) {
        printf("Write failed\n");
        sp_close(port);
        sp_free_port(port);
        return strdup(NO_COM_PORT);;
    }

    printf("Sent %d bytes\n", bytes_written);

    //wait for response
    unsigned char response[4096];

    // Wait up to 2000ms for reply
    int bytes_read = sp_blocking_read(port, response, sizeof(response) - 1, 2000);

    if (bytes_read >= 2) {

        unsigned short response_header =
            (response[0] << 8) | response[1];

        if ((response_header & 0xFF00) != 0x5000) {
            printf("Unexpected response header\n");
            sp_close(port);
            sp_free_port(port);
            return strdup(NO_COM_PORT);;
        }
    }

    if (bytes_read > 0) {
        response[bytes_read] = '\0';  // null terminate for printing

        printf("Received %d bytes\n", bytes_read);
        printf("Raw response bytes: ");

        for (int i = 0; i < bytes_read; i++) {
            printf("%02X ", response[i]);
        }

        printf("\n");

        if (bytes_read > 2) {

            int json_length = bytes_read - 2;
            json_string_heap = (char*)malloc(json_length + 1);
            if(!json_string_heap){
                sp_close(port);
                sp_free_port(port);
                printf("Error with initializing json data\n");
                return NULL;
            }



            memcpy(json_string_heap, &response[2], json_length);
            json_string_heap[json_length] = '\0';

            printf("JSON Response:\n%s\n", json_string_heap);
        }
    }
    else if (bytes_read == 0) {
        printf("No response (timeout)\n");
    }
    else {
        printf("Read error\n");
    }

    sp_close(port);
    sp_free_port(port);

    return json_string_heap;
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
        return NULL;
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port))) {
            printf("Port verification failed inside populateAll().\n");
            return strdup(NO_COM_PORT);;
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
    }

    //Pass NULL payload for updating an entire page
    return write_to_port(verified_port, header, NULL, 0);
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
        return NULL;
    }

    if (!port_verified) {
        if (!find_com_port(0x8000, 0x5000, verified_port, sizeof(verified_port))) {
            printf("Port verification failed inside updateValue().\n");
            return strdup(NO_COM_PORT);;
        }
        port_verified = 1;
        printf("Port verified: %s\n", verified_port);
    }

    return write_to_port(verified_port, header, (const unsigned char*)payload, strlen(payload));
}

/*Need main function for testing. Do not think will use main function in 
    desktop application though because I will want everything triggered
    by the JS interactions */
int main() {

    printf("---- OSCAR USB Backend Test ----\n\n");

    /*VERIFY COM PORT (Handshake Test) */

    printf("Searching for device...\n");

    if (!find_com_port(
            0x8000,        // Handshake header (GetConnection)
            0x5000,        // Expected ACK from firmware
            verified_port,
            sizeof(verified_port))) 
    {
        printf("❌ Device not found.\n");
        return 1;
    }

    port_verified = 1;
    printf("Verified device on port: %s\n\n", verified_port);


    /*TEST populateAll()*/

    printf("Testing populateAll(\"GetInitialValuesVolt\")...\n");

    char* populate_response = populateAll("GetInitialValuesVolt");

    if (populate_response == NULL) {
        printf("populateAll failed.\n");
    } else {
        printf("populateAll Success:\n%s\n\n", populate_response);
        free(populate_response);
    }


    /* TEST updateValue()  */

    printf("Testing updateValue(\"SetVoltMeter\", \"3\")...\n");

    char* update_response = updateValue("SetVoltMeter", "3");

    if (update_response == NULL) {
        printf("updateValue failed.\n");
    } else {
        printf("updateValue Success:\n%s\n\n", update_response);
        free(update_response);
    }


    printf("---- Test Complete ----\n");

    return 0;
}