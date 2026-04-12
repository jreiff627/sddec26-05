////////////////////////////////////////
// USB communication implementation
// Handles message recieving and
// and responses
//
//
//
// Initial Design by PZ 2/6/26
////////////////////////////////////////
#ifndef USBCOMMS_H_
#define USBCOMMS_H_

//includes//////////////

#include "cJSON.h"
#include "CRC.h"
#include <string.h>
#include <stdlib.h>
#include "tusb.h"
#include "cmsis_os.h"
#include "main.h"


//Variables/////////////


//Structs///////////////

//enums/////////////////

//Enum to define the messages that are coming from the PC
typedef enum
{
	//general connection check command
	e_GetConnection =				0x8000u,

	//Power and Battery Section
	e_SetVoltMeterSource =			0x8001u,
	e_SetCurrentMeterSource =		0x8002u,
	e_SetMinCellVoltage =			0x8003u,
	e_SetWarningCellVoltage =		0x8004u,
	e_SetBatteryCapacity =			0x8005u,
	e_SetVoltageCalibrationOffset =	0x8006u,
	e_SetCurrentScale =				0x8007u,
	e_SetCurrentOffset =			0x8008u,

	e_GetInitalValuesVolt =			0x8009u,

	//Power and Battery Section - Power State info
	e_GetPowerStateConnection =		0x800Au,
	e_GetPowerStateBatVolt = 		0x800Bu,
	e_GetPowerStatemAhUsed =  		0x800Cu,
	e_GetPowerStateCurrentDraw =	0x800Du,

	//Second COM port streaming
	e_StartQuaternionStream	=			0x8500u,
	e_StopQuaternionStream	=			0x8501u,



} RecieveMessageType;


//Enum to define the messages that are being sent in response to the PC commands
typedef enum
{
	//General connection check
	e_ResGetConnection =				0x5000u,

	//Power and Battery Section
	e_ResSetVoltMeterSource =			0x5001u,
	e_ResSetCurrentMeterSource =		0x5002u,
	e_ResSetMinCellVoltage =			0x5003u,
	e_ResSetWarningCellVoltage =		0x5004u,
	e_ResSetBatteryCapacity =			0x5005u,
	e_ResSetVoltageCalibrationOffset =	0x5006u,
	e_ResSetCurrentScale =				0x5007u,
	e_ResSetCurrentOffset =				0x5008u,

	e_ResGetInitalValuesVolt = 			0x5009u,

	//Power and Battery Section - Power State info
	e_ResGetPowerStateConnection =		0x500Au,
	e_ResGetPowerStateBatVolt = 		0x500Bu,
	e_ResGetPowerStatemAhUsed =  		0x500Cu,
	e_ResGetPowerStateCurrentDraw =		0x500Du,

	//Second COM port streaming
	e_ResStartQuaternionStream	=		0x5500u,
	e_ResStopQuaternionStream	=		0x5501u,

} ResponseMessageType;

typedef enum
{
	//handshake command
	e_GetStreamingConnection	=		0x4000u,
	e_QuaternionData =					0x4001u,

} StreamingMessageType;

typedef enum
{
	//handshake command
	e_ResGetStreamingConnection	=		    0x2000u,
	e_ResQuaternionData =					0x2001u,

} StreamingResponseMessageType;


//Enum to define the message error detected
typedef enum
{
	e_ErrorUknownCommand =				0xFFFFu,
	e_CRCFailure	=					0xFFFEu,
} MessageErrorType;


//Enum to define a boolean type
typedef enum
{
	e_TRUE,
	e_FALSE,
} BOOL;

typedef enum
{
	e_Streaming,
	e_NotStreaming,
} QuaternionStreamState;

//prototypes///////////////

BOOL USBComms_COM1_MessageHandler(uint8_t* Buf, uint8_t itf);
BOOL USBComms_COM2_MessageHandler(uint8_t* Buf, uint8_t itf);
QuaternionStreamState USBComms_GetStreamingState();
BOOL USBComms_SendQuaterions(cJSON *ResponseJSON);


#endif /* USBCOMMS_H_ */

