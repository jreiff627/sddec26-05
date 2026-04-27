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
#include "dshot.h"
#include <string.h>
#include <stdlib.h>
#include "tusb.h"
#include "cmsis_os.h"
#include "main.h"
#include "ICM40609.h"
#include "BNO055.h"
#include "ENS220.h"
#include "Revision.h"


//Variables/////////////
extern volatile uint8_t resetQuatFlag;

//Structs///////////////

//enums/////////////////

//Enum to define the messages that are coming from the PC
typedef enum
{
	//general connection check command
	e_GetConnection =					0x8000u,

	//Power and Battery Section
	e_SetVoltMeterSource =				0x8001u,
	e_SetCurrentMeterSource =			0x8002u,
	e_SetMinCellVoltage =				0x8003u,
	e_SetWarningCellVoltage =			0x8004u,
	e_SetBatteryCapacity =				0x8005u,
	e_SetVoltageCalibrationOffset =		0x8006u,
	e_SetCurrentScale =					0x8007u,
	e_SetCurrentOffset =				0x8008u,

	e_GetInitalValuesVolt =				0x8009u,

	//Power and Battery Section - Power State info
	e_GetPowerStateConnection =			0x800Au,
	e_GetPowerStateBatVolt = 			0x800Bu,
	e_GetPowerStatemAhUsed =  			0x800Cu,
	e_GetPowerStateCurrentDraw =		0x800Du,

	e_GetFirmwareVersion = 				0x800Eu,

	//Setup and  Port Page
	e_GetSetupPortPageData = 			0x8100u,
	e_SetAccelCal = 					0x8101u,
	e_SetGyroCal = 						0x8102u,
	e_SetMagCal = 						0x8103u,
	e_SetResetCalToDefault = 			0x8104u,


	//Configuration Section - System Configuration
	e_GetMaxPIDLoopUpdateFreq =			0x8202u,

	//Motor Section - Motor Page
	e_GetMotorPage = 					0x8400u,

	//Motor Section - ESC / Motor Features
	e_SetDShotSpeed =					0x8401u,
	e_SetMotorStop =					0x8402u,
	e_ReleaseMotorStop =				0x8403u,
	e_SetUARTTelemetryLineEnabled =		0x8404u,
	e_SetUARTTelemetryLineDisabled =	0x8405u,
	e_SetMotorIdleValue =				0x840Eu,

	//Motor Section - Motor Direction
	e_SetMotorsReversed = 				0x8406u,
	e_SetMotorsDefault = 				0x8407u,

	//Motor Section - Motor Outputs
	e_SetMotorOneThrottle =				0x8408u,
	e_SetMotorTwoThrottle =				0x8409u,
	e_SetMotorThreeThrottle =			0x840Au,
	e_SetMotorFourThrottle =			0x840Bu,
	e_SetMasterThrottle=				0x840Fu,

	//Motor Section - Motor Control
	e_SetMotorControlEnable =			0x840Cu,
	e_SetMotorControlDisable =			0x840Du,

	// Configuration Stuff  – Configuration Page 0x82xx series
	e_GetConfigPageData= 		0x8200u,
	e_SetGyroUpdateFreq= 		0x8201u,  //included on get page data
	e_SetAccelEnable= 			0x8203u,  //included on get page data
	e_SetBarometerEnable=		0x8204u,  //included on get page data
	e_SetMagEnable=				0x8205u,  //included on get page data
	e_SetRollDeg	=			0x8206u,  //included on get page data
	e_SetPitchDeg=				0x8207u,  //included on get page data
	e_SetYawDeg	=				0x8208u,  //included on get page data
	e_SetMagAlign=				0x8209u,  //included on get page data
	e_SetPilotName = 			0x820Au,  //included on get page data
	e_SetDroneName = 			0x820Bu,  //included on get page data
	e_SetGPSEnabled= 			0x820Cu,  //included on get page data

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

	e_ResFirmwareVersion = 				0x500Eu,

	e_ResGetSetupPortPageData = 		0x5100u,
	e_ResSetAccelCal = 					0x5101u,
	e_ResSetGyroCal = 					0x5102u,
	e_ResSetMagCal = 					0x5103u,
	e_ResSetResetCalToDefault = 		0x5104u,

	// Configuration Stuff  – Configuration Page 0x52xx series
	e_ResGetConfigPageData= 		0x5200u,
	e_ResSetGyroUpdateFreq= 		0x5201u,  //included on get page data
	e_ResSetMaxPIDLoopUpdateFreq =	0x5202u,  //included on get page data
	e_ResSetAccelEnable= 			0x5203u,  //included on get page data
	e_ResSetBarometerEnable=		0x5204u,  //included on get page data
	e_ResSetMagEnable=				0x5205u,  //included on get page data
	e_ResSetRollDeg	=				0x5206u,  //included on get page data
	e_ResSetPitchDeg=				0x5207u,  //included on get page data
	e_ResSetYawDeg	=				0x5208u,  //included on get page data
	e_ResSetMagAlign=				0x5209u,  //included on get page data
	e_ResSetPilotName = 			0x520Au,  //included on get page data
	e_ResSetDroneName = 			0x520Bu,  //included on get page data
	e_ResSetGPSEnabled= 			0x520Cu,  //included on get page data

	//Motor Section - Motor Page
	e_ResGetMotorPage = 				0x5400u,

	//Motor Section - ESC / Motor Features
	e_ResSetDShotSpeed =				0x5401u,
	e_ResSetMotorStop =					0x5402u,
	e_ResReleaseMotorStop =				0x5403u,
	e_ResSetUARTTelemetryLineEnabled =	0x5404u,
	e_ResSetUARTTelemetryLineDisabled =	0x5405u,
	e_ResSetMotorIdleValue =			0x540Eu,

	//Motor Section - Motor Direction
	e_ResSetMotorsReversed = 			0x5406u,
	e_ResSetMotorsDefault = 			0x5407u,

	//Motor Section - Motor Outputs
	e_ResSetMotorOneThrottle =			0x5408u,
	e_ResSetMotorTwoThrottle =			0x5409u,
	e_ResSetMotorThreeThrottle =		0x540Au,
	e_ResSetMotorFourThrottle =			0x540Bu,
	e_ResSetMasterThrottle=				0x540Fu,

	//Motor Section - Motor Control
	e_ResSetMotorControlEnable =		0x540Cu,
	e_ResSetMotorControlDisable =		0x540Du,
	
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

