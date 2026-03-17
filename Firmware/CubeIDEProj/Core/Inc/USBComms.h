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
#include "usbd_cdc_if.h"
#include "CRC.h"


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

	//IMU functions
	e_GetRoll =				0x8010u,
	e_GetPitch = 			0x8011u,
	e_GetYaw =  			0x8012u,
	e_GetQuaternionW =		0x8013u,
	e_GetQuaternionX =		0x8014u,
	e_GetQuaternionY = 		0x8015u,
	e_GetQuaternionZ =  	0x8016u,
	e_GetHeading =			0x8017u,
	e_SetGyroCal =			0x5018u,
	e_SetAccelCal =			0x5019u,
	e_SetMagCal =			0x501Au,
	e_SendPageData = 		0x801Bu,

	//UPDATE DOCUMENTATION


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

	//IMU functions
	e_ResGetRoll =				0x5010u,
	e_ResGetPitch = 			0x5011u,
	e_ResGetYaw =  				0x5012u,
	e_ResGetQuaternionW =		0x5013u,
	e_ResGetQuaternionX =		0x5014u,
	e_ResGetQuaternionY = 		0x5015u,
	e_ResGetQuaternionZ =  		0x5016u,
	e_ResGetHeading =			0x5017u,
	e_ResSetGyroCal =			0x5018u,
	e_ResSetAccelCal =			0x5019u,
	e_ResSetMagCal =			0x501Au,
	e_ResSendPageData = 		0x501Bu,

} ResponseMessageType;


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

//prototypes///////////////

BOOL USBComms_MessageHandler(uint8_t* Buf, uint32_t *Len);


#endif /* USBCOMMS_H_ */

