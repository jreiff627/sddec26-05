// #include <node_api.h>
// #include <libserialport.h>
// #include <fcntl.h>   // File control definitions
// #include <errno.h>   // Error number definitions
// #include <termios.h> // POSIX terminal control definitions
// #include <unistd.h>  // UNIX standard function definitions
// #include <stdio.h>
// #include <string.h>

// napi_value GetLibStatus(napi_env env, napi_callback_info info) {
//     napi_value status;
//     // This string comes from your C backend
//     const char* message = "Backend Connected (libserialport active)";
//     napi_create_string_utf8(env, message, NAPI_AUTO_LENGTH, &status);
//     return status;
// }

// napi_value Init(napi_env env, napi_value exports) {
//     napi_property_descriptor desc = { "getLibStatus", 0, GetLibStatus, 0, 0, 0, napi_default, 0 };
//     napi_define_properties(env, exports, 1, &desc);
//     return exports;
// }

// NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)

/*C interface for Node-API. Allows C code to create JS values/functions*/
//#include <node_api.h>   

/*Dummy library needed to make USB easier with custom implementation.
    Provides the sp functions and configurations functions. */
#include <libserialport.h>
//#include <node_api.n>
/*Standard C librarys*/
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

//To compile: gcc -o test.exe USBCommunication.c -lserialport -lsetupapi


/*Windows create thread*/
#include <windows.h>

#define READ_BUFFER_SIZE 1024
#define COM_PORT "COM3"
#define BAUD_RATE 115200
#define START_BITS 1
#define STOP_BITS 1
#define DATA_BITS 8


// // UART port. Windows way to identify thread
// static HANDLE worker_thread = NULL;

// //Flag to control worker thread. Tells compiler the 
// // value can change unexpectedly and from another thread
// static volatile int running = 0;

// /*napi_threadsafe_function: node N-API type to safely call JS 
// function from another thread*/
// static napi_threadsafe_function tsfn = NULL;

// /*napi_deferred: Node N-API type representing a JS promise that
// hasn't resolved yet*/
// static napi_deferred current_deferred = NULL;


/*DWORD: Windows 32-bit unsigned integer. For thread IDs*/

/*struct sp_port*: libserialport ype representing a serial port*/

/*Need a function to open the port*/
// struct sp_port* open_com_port(const char* port_name, int baud_rate){

// }

/* Helper function for error handling. 
    This example was taken from the libserialport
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

/* This function reads from a port. Most of the time
    our stuff is setup to only send us information
    as a response to what we send but if/when we setup
    receiving a constant stream of data for streaming
    or we that display that will show the orientation
    of the drone this code will probably be helpful

Need a function to read from the port*/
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


/*
//general connection check command
e_GetConnection =				0x8000u,

//Power and Battery Section
e_SetVoltMeterSource =			0x8001u,
e_SetCurrentMeterSource =			0x8002u,
e_SetMinCellVoltage =			0x8003u,
e_SetWarningCellVoltage =			0x8004u,
e_SetBatteryCapacity =			0x8005u,
e_SetVoltageCalibrationOffset =		0x8006u,
e_SetCurrentScale =				0x8007u,
e_SetCurrentOffset =				0x8008u,*/


/*Use sp_blocking_write(port, buf, count, timeout_ms)
    Only different between this and sp_blocking_read is
    buf containts the bytes to write, count is the request
    number of bytes to write and on success it will return
    the number of bytes written on success. Can use this to
    get a success rate*/
/* Function that writes to port. Will be called by another function
    that is called from JS files. 

    TODO: Will need to be updated to return the json formatted value to 
    JS file that called this.

*/
int write_to_port(const char *port_name, unsigned short header, const unsigned char *payload, int payload_length){

    struct sp_port *port;

    //Get port
    if(sp_get_port_by_name(port_name, &port) != SP_OK){
        printf("Failed to get port\n");
        return -1;
    }

    //Open for read + write
    if(sp_open(port, SP_MODE_READ_WRITE) != SP_OK){
        printf("Failed to open port\n");
        return -1;
    }

    //configure
    check(sp_set_baudrate(port, BAUD_RATE));
    check(sp_set_bits(port, DATA_BITS));
    check(sp_set_parity(port, SP_PARITY_NONE));
    check(sp_set_stopbits(port, STOP_BITS));

    printf("Sending handshake...\n");

    //Build handshake packet
    unsigned char packet[256];
    int index = 0;

    //header
    packet[index++] = (header >> 8) & 0xFF;
    packet[index++] = header & 0xFF;

    //Example payload
    //const char *payload = "Hello";
    //int payload_len = strlen(payload);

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
        return -1;
    }


    printf("Sent %d bytes\n", bytes_written);

    /*Validating header example:
    
    if (bytes_read >= 2) {
        unsigned short header = (response[0] << 8) | response[1];

        if (header == 0x9000) {
            printf("Valid ACK received\n");
        } else {
            printf("Unexpected header: 0x%04X\n", header);
        }
    }*/

    /*If nothing prints add check(sp_flush(port, SP_BUF_INPUT));*/


    //wait for response
    unsigned char response[256];

    // Wait up to 2000ms for reply
    int bytes_read = sp_blocking_read(port, response, sizeof(response) - 1, 2000);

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

            char json_string[256];

            memcpy(json_string, &response[2], json_length);
            json_string[json_length] = '\0';

            printf("JSON Response:\n%s\n", json_string);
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

    return 0;
}

/*Need a function to close the port*/
int close_port(struct sp_port *port_struct){
    check(sp_close(port_struct));
    sp_free_port(port_struct);
    return 0;
}

/*Need a function to test connection to the port after opening*/

/*Need a function to match header name with nums*/

/*Need a function to populate whole page*/

/*Need a function to send request for 1 item at a time*/


/*Need main function for testing. Do not think will use main function in 
    desktop application though because I will want everything triggered
    by the JS interactions */
int main(){
    const char *json = "{\"Connected\": true }";


    if(write_to_port(COM_PORT, 0x8000, (const unsigned char*)json, strlen(json)) != 0){
        printf("handshake failed\n");
        return 1;
    }

    printf("Handshake send Successfully\n");

    return 0;
}

//Need to connect to N-API for JS

// napi_value Init(napi_env env, napi_value exports){
//     return exports;
// }

// NAPI_MODULE(NODE_GYP_MODULE_NAME, Init)