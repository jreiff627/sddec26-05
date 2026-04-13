////////////////////////////////////////
// USB communication implementation
// Handles message recieving and
// and responses
//
//
//
// Initial Design by PZ 2/6/26
////////////////////////////////////////


#include "USBComms.h"

//defines/////////////
#define SIZE_OF_COMMAND_IN_BYTES 2
#define SIZE_OF_CRC_IN_BYTES 2
#define SIZE_OF_LEN_DATA_IN_BYTES 4
#define APP_TX_DATA_SIZE 2048
#define APP_RX_DATA_SIZE 2048
#define COM_PORT_1 0
#define COM_PORT_2 1

//variables////////////
uint8_t TxBuf[APP_TX_DATA_SIZE];
uint8_t QuaternionTxBuf[APP_TX_DATA_SIZE];
uint8_t RxBuf[APP_RX_DATA_SIZE];
QuaternionStreamState CurrentState = e_NotStreaming;
//extern osSemaphoreId_t QuaternionSemHandle;



//////////////////////////////////////////////////////////////
/// Function: tud_cdc_rx_cb
///
/// Description: Receive call back for the Tiny USB driver
///
///
/// Inputs: uint8_t itf (device identifier)
///
///
/// Outputs:
///
///
///////////////////////////////////////////////////////////////
void tud_cdc_rx_cb(uint8_t itf)
{
	//read in the data that was received
	tud_cdc_n_read(itf, RxBuf, sizeof(RxBuf));

	//Go to the COM port specific message handler
	if(itf == COM_PORT_1)
	{
		USBComms_COM1_MessageHandler(RxBuf, itf);
	}
	else
	{
		USBComms_COM2_MessageHandler(RxBuf, itf);
	}
}


//////////////////////////////
// Function to handle the messages
// coming in from USB.
//
// Takes in buffer addr and length
//
// returns a boolean to measure success
/////////////////////////////
BOOL USBComms_COM1_MessageHandler(uint8_t* Buf, uint8_t itf)
{
	//Grabs the first byte, shifts, and grabs the second byte
	uint16_t cmd = ((uint16_t)Buf[0] << 8) | Buf[1];
	ResponseMessageType ResponseCmd;
	cJSON *ResponseJSON;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint16_t CRC_Check = 0u;
	uint32_t TransmissionLength = 0u;
	uint32_t Len = ((uint32_t)Buf[2] >> 8) | Buf[3];
	Len |= ((uint32_t)Buf[4] << 8) | Buf[5];
	Len += 6;

	//Receiving and Storing Data Helpers
	uint32_t payloadLen = Len - 6 - 2; // remove header (6) and CRC (2)

	char payload[payloadLen]; //FIXME init the payload receive
	for(int i= 0; i < payloadLen; i++){

		payload[i] = RxBuf[6 + i];
	}

	CRC_Check = CRC_crc16_ccitt(Buf, Len - 2);


	if(CRC_Check == (((uint16_t)Buf[Len -2] << 8) | Buf[Len - 1]))
	{

		switch(cmd)
		{
			case(e_GetConnection):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Connected", "True");
				ResponseCmd = e_ResGetConnection;
				break;
			}

			case (e_SetVoltMeterSource):
			{
				//Get whatever data was sent

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetVoltMeterSource", "Done");
				ResponseCmd = e_ResSetVoltMeterSource;
				break;
			}
			case (e_SetCurrentMeterSource):
			{
				//Process Data


				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetCurrentMeterSource", "Done");
				ResponseCmd = e_ResSetCurrentMeterSource;
				break;
			}

			case (e_SetMinCellVoltage):
			{
				//Process Data


				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMinCellVoltage", "Done");
				ResponseCmd = e_ResSetMinCellVoltage;
				break;
			}

			case (e_SetWarningCellVoltage):
			{
				//Process Data


				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetWarningCellVoltage", "Done");
				ResponseCmd = e_ResSetWarningCellVoltage;

				break;
			}

			case (e_SetBatteryCapacity):
			{

				//Process Data

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetBatteryCapacity", "Done");
				ResponseCmd = e_ResSetBatteryCapacity;
				break;
			}

			case(e_SetVoltageCalibrationOffset):
			{

				//Process Data

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetVoltageCalibrationOffset", "Done");
				ResponseCmd = e_ResSetVoltageCalibrationOffset;
				break;
			}

			case (e_SetCurrentScale):
			{
				//Process Data

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetCurrentScale", "Done");
				ResponseCmd = e_ResSetCurrentScale;

				break;
			}

			case (e_SetCurrentOffset):
			{

				//Process Data

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetCurrentOffset", "Done");
				ResponseCmd = e_ResSetCurrentOffset;
				break;
			}

			case (e_GetInitalValuesVolt):
			{
				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "name", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* VoltageJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(VoltageJSON, "VoltMeterSource", "ESC Telemetry");
				cJSON_AddStringToObject(VoltageJSON, "CurrentMeterSource", "Onboard ADC");

				//Create a JSON object for all the numbers to be used
				cJSON* JSONValue = cJSON_CreateNumber(5.65);
				cJSON* JSONValue2 = cJSON_CreateNumber(15.5);
				cJSON* JSONValue3 = cJSON_CreateNumber(16);
				cJSON* JSONValue4 = cJSON_CreateNumber(3.457);
				cJSON* JSONValue5 = cJSON_CreateNumber(1.23);
				cJSON* JSONValue6 = cJSON_CreateNumber(0.67);

				cJSON* JSONValue7 = cJSON_CreateNumber(8.8);
				cJSON* JSONValue8 = cJSON_CreateNumber(54.3);
				cJSON* JSONValue9 = cJSON_CreateNumber(12.1);

				//Add each number with a name to the JSON that holds all the data
				cJSON_AddItemToObject(VoltageJSON, "MinCellVoltage", JSONValue);
				cJSON_AddItemToObject(VoltageJSON, "WarningCellVoltage", JSONValue2);
				cJSON_AddItemToObject(VoltageJSON, "BatteryCapacity", JSONValue3);
				cJSON_AddItemToObject(VoltageJSON, "VoltageCalibrationOffset", JSONValue4);
				cJSON_AddItemToObject(VoltageJSON, "CurrentScale", JSONValue5);
				cJSON_AddItemToObject(VoltageJSON, "CurrentOffset", JSONValue6);
				cJSON_AddStringToObject(VoltageJSON, "PowerStateConnected", "True");
				cJSON_AddItemToObject(VoltageJSON, "PowerStateBatteryVoltage", JSONValue7);
				cJSON_AddItemToObject(VoltageJSON, "PowerStatemAHUsed", JSONValue8);
				cJSON_AddItemToObject(VoltageJSON, "PowerStateCurrentDraw", JSONValue9);


				//Add the data JSON to the over-arching JSON
				cJSON_AddItemToObject(ResponseJSON, "VoltagePageValues", VoltageJSON);

				ResponseCmd = e_ResGetInitalValuesVolt;
				break;
			}

			case(e_GetPowerStateConnection):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Connected", "True");
				ResponseCmd = e_ResGetPowerStateConnection;
				break;
			}

			case(e_GetPowerStateBatVolt):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* VoltageJSON = cJSON_CreateObject();
				cJSON* JSONValue = cJSON_CreateNumber(25);

				cJSON_AddItemToObject(VoltageJSON, "Battery Voltage", JSONValue);

				cJSON_AddItemToObject(ResponseJSON, "Power State Battery Voltage", VoltageJSON);
				ResponseCmd = e_ResGetPowerStateBatVolt;
				break;
			}

			case(e_GetPowerStatemAhUsed):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* mAhJSON = cJSON_CreateObject();
				cJSON* JSONValue = cJSON_CreateNumber(1000);

				cJSON_AddItemToObject(mAhJSON, "mAh Used", JSONValue);

				cJSON_AddItemToObject(ResponseJSON, "Power State mAh Used", mAhJSON);
				ResponseCmd = e_ResGetPowerStatemAhUsed;
				break;
			}

			case(e_GetPowerStateCurrentDraw):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* CurrentDrawJSON = cJSON_CreateObject();
				cJSON* JSONValue = cJSON_CreateNumber(250);

				cJSON_AddItemToObject(CurrentDrawJSON, "Current Draw", JSONValue);

				cJSON_AddItemToObject(ResponseJSON, "Power State Current Draw", CurrentDrawJSON);
				ResponseCmd = e_ResGetPowerStateCurrentDraw;
				break;
			}

			//------------------------------- CONFIGURATION PAGE CASES -------------------------------
			case(e_GetConfigPageData):
			{
				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ConfigurationPage", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* ConfigurationJSON = cJSON_CreateObject();

				//create Num Data
				cJSON* GyroUpFreqJSONValue = cJSON_CreateNumber(2000);  //FIXME DUMMY DATA
				cJSON* PIDLoopFreqJSONValue = cJSON_CreateNumber(8000);  //FIXME DUMMY DATA
				cJSON* AccelEnabledJSONValue = cJSON_CreateNumber(1);  //FIXME DUMMY DATA
				cJSON* BarEnabledJSONValue = cJSON_CreateNumber(1);  //FIXME DUMMY DATA
				cJSON* MagEnabledJSONValue = cJSON_CreateNumber(1);  //FIXME DUMMY DATA
				cJSON* RollDegCalJSONValue = cJSON_CreateNumber(0);  //FIXME DUMMY DATA
				cJSON* PitchDegCalJSONValue = cJSON_CreateNumber(0);  //FIXME DUMMY DATA
				cJSON* YawDegCalJSONValue = cJSON_CreateNumber(0);  //FIXME DUMMY DATA
				cJSON* GPSEnabledJSONValue = cJSON_CreateNumber(0);  //FIXME DUMMY DATA

				cJSON_AddItemToObject(ConfigurationJSON, "GyroUpFreq", GyroUpFreqJSONValue); 	//GyroUpFreq
				cJSON_AddItemToObject(ConfigurationJSON, "PIDLoopFreq", PIDLoopFreqJSONValue); 	//PIDLoopFreq
				cJSON_AddItemToObject(ConfigurationJSON, "AccelEnabled", AccelEnabledJSONValue); //AccelEnabled
				cJSON_AddItemToObject(ConfigurationJSON, "BarEnabled", BarEnabledJSONValue); //BarEnabled
				cJSON_AddItemToObject(ConfigurationJSON, "MagEnabled", MagEnabledJSONValue); //MagEnabled
				cJSON_AddItemToObject(ConfigurationJSON, "RollDegCal", RollDegCalJSONValue); 	//RollDegCal
				cJSON_AddItemToObject(ConfigurationJSON, "PitchDegCal", PitchDegCalJSONValue); 	//PitchDegCal
				cJSON_AddItemToObject(ConfigurationJSON, "YawDegCal", YawDegCalJSONValue); 	//YawDegCal
				cJSON_AddStringToObject(ConfigurationJSON, "MagAlign", "default"); //MagAlign
				cJSON_AddStringToObject(ConfigurationJSON, "PilotName", "PilotyMcPilotFace"); //PilotName
				cJSON_AddStringToObject(ConfigurationJSON, "DroneName", "DronyMcDroneFace"); //DroneName
				cJSON_AddItemToObject(ConfigurationJSON, "GPSEnabled", GPSEnabledJSONValue); 	//GPSEnabled

				//add to over-arching JSON object
				cJSON_AddItemToObject(ResponseJSON, "ConfigurationPageValues", ConfigurationJSON);
				ResponseCmd = e_ResGetConfigPageData;
				break;
			}

			case (e_SetGyroUpdateFreq):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "GyroUpFreq", "Done");
				ResponseCmd = e_ResSetGyroUpdateFreq;
				break;
			}


			case (e_SetAccelEnable):
			{
				ResponseJSON = cJSON_CreateObject();

				int value = atoi(payload);

				if(value == 0){
					cJSON_AddStringToObject(ResponseJSON, "AccelDisabled", "Done");
				}

				else if(value == 1){
					cJSON_AddStringToObject(ResponseJSON, "AccelEnabled", "Done");
				}
				else{
					cJSON_AddStringToObject(ResponseJSON, "DidNotReceiveProperly", "Done");
				}

				ResponseCmd = e_ResSetAccelEnable;
				break;
			}

			case (e_SetBarometerEnable):
			{
				ResponseJSON = cJSON_CreateObject();

				int value = atoi(payload);

				if(value == 0){
					cJSON_AddStringToObject(ResponseJSON, "BarDisabled", "Done");
				}
				else if(value == 1){
					cJSON_AddStringToObject(ResponseJSON, "BarEnabled", "Done");
				}

				ResponseCmd = e_ResSetBarometerEnable;
				break;
			}

			case (e_SetMagEnable):
			{
				ResponseJSON = cJSON_CreateObject();

				int value = atoi(payload);

				if(value == 0){
					cJSON_AddStringToObject(ResponseJSON, "MagDisabled", "Done");
				}
				else if(value == 1){
					cJSON_AddStringToObject(ResponseJSON, "MagEnabled", "Done");
				}

				ResponseCmd = e_ResSetMagEnable;
				break;
			}

			case (e_SetRollDeg):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "RollDegCal", "Done");
				ResponseCmd = e_ResSetRollDeg;
				break;
			}

			case (e_SetPitchDeg):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "PitchDegCal", "Done");
				ResponseCmd = e_ResSetPitchDeg;
				break;
			}

			case (e_SetYawDeg):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "YawDegCal", "Done");
				ResponseCmd = e_ResSetYawDeg;
				break;
			}

			case (e_SetMagAlign):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "MagAlign", "Done");
				ResponseCmd = e_ResSetMagAlign;
				break;
			}

			case (e_SetPilotName):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "PilotName", "Done");
				ResponseCmd = e_ResSetPilotName;
				break;
			}

			case (e_SetDroneName):
			{
				//FIXME Process Data
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "DroneName", "Done");
				ResponseCmd = e_ResSetDroneName;
				break;
			}

			case (e_SetGPSEnabled):
			{
				ResponseJSON = cJSON_CreateObject();

				int value = atoi(payload);
				if(value == 0){
					cJSON_AddStringToObject(ResponseJSON, "GPSDisabled", "Done");
				}
				else if(value == 1){
					cJSON_AddStringToObject(ResponseJSON, "GPSEnabled", "Done");
				}

				ResponseCmd = e_ResSetGPSEnabled;
				break;
			}


			//------------------------------- END CONFIGURATION PAGES -------------------------------
			case(e_StartQuaternionStream):
			{
				CurrentState = e_Streaming;
				osSemaphoreRelease(QuaternionSemHandle);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Started", "True");
				ResponseCmd = e_ResStartQuaternionStream;
				tud_cdc_n_write_flush(1);
				break;
			}

			case(e_StopQuaternionStream):
			{
				CurrentState = e_NotStreaming;
				tud_cdc_n_write_flush(1);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Stopped", "True");
				ResponseCmd = e_ResStopQuaternionStream;
				break;
			}


			default:
			{
				ResponseCmd = e_ErrorUknownCommand;
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Error", "Unknown CMD");
			}
		}
	}
	else
	{
		ResponseCmd = e_CRCFailure;
	}

	//clear the transmit buffer before filling
	memset(TxBuf, 0, sizeof(TxBuf));

	//Load the command header for the response
	TxBuf[0] = (uint8_t)(ResponseCmd >> 8);
	TxBuf[1] = (uint8_t)(ResponseCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	TxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
    TxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	TxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	TxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&TxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(TxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	TxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	TxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte

	//transmit the response
	tud_cdc_n_write(COM_PORT_1, TxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);
	tud_cdc_n_write_flush(itf);


	return e_TRUE;
}

//////////////////////////////////////////////////////////////
/// Function: USBComms_COM2_MessageHandler
///
/// Description: Message handler for the messages sent across
///				the second COM port
///
///
/// Inputs: uint8_t* Buf,  uint8_t itf (Device Identifier)
///
///
/// Outputs: boolean
///
///
///////////////////////////////////////////////////////////////
BOOL USBComms_COM2_MessageHandler(uint8_t* Buf, uint8_t itf)
{
	//Grabs the first byte, shifts, and grabs the second byte
	uint16_t cmd = ((uint16_t)Buf[0] << 8) | Buf[1];
	StreamingResponseMessageType ResponseCmd;
	cJSON *ResponseJSON;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint16_t CRC_Check = 0u;
	uint32_t TransmissionLength = 0u;
	uint32_t Len = ((uint32_t)Buf[2] >> 8) | Buf[3];
	Len |= ((uint32_t)Buf[4] << 8) | Buf[5];
	Len += 6;

	CRC_Check = CRC_crc16_ccitt(Buf, Len - 2);

	if(CRC_Check == (((uint16_t)Buf[Len -2] << 8) | Buf[Len - 1]))
	{

		switch(cmd)
		{
			case(e_GetStreamingConnection):
			{


				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Connected", "True");
				ResponseCmd = e_ResGetConnection;
				break;
			}


			default:
			{
				ResponseCmd = e_ErrorUknownCommand;
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Error", "Unknown CMD");
			}

		}

	}
	else
	{
		ResponseCmd = e_CRCFailure;
	}

	//clear the transmit buffer before filling
	memset(QuaternionTxBuf, 0, sizeof(TxBuf));

	//Load the command header for the response
	QuaternionTxBuf[0] = (uint8_t)(ResponseCmd >> 8);
	QuaternionTxBuf[1] = (uint8_t)(ResponseCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	QuaternionTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	QuaternionTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	QuaternionTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	QuaternionTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&QuaternionTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(QuaternionTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	QuaternionTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	QuaternionTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte

	//transmit the response
	tud_cdc_n_write(COM_PORT_2, QuaternionTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);
	tud_cdc_n_write_flush(itf);


	return e_TRUE;

}

//////////////////////////////////////////////////////////////
/// Function: USBComms_SendQuaterions
///
/// Description:Function to load the quaternion buffer to be sent out
///
///
/// Inputs: cJSON* ResponseJSON
///
///
/// Outputs: Boolean
///
///
///////////////////////////////////////////////////////////////
BOOL USBComms_SendQuaterions(cJSON *ResponseJSON)
{

	StreamingResponseMessageType QuaternionCmd = e_QuaternionData;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint32_t TransmissionLength = 0u;

	//clear the transmit buffer before filling
	memset(QuaternionTxBuf, 0, sizeof(TxBuf));

	//Load the command header for the response
	QuaternionTxBuf[0] = (uint8_t)(QuaternionCmd >> 8);
	QuaternionTxBuf[1] = (uint8_t)(QuaternionCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	QuaternionTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	QuaternionTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	QuaternionTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	QuaternionTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&QuaternionTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(QuaternionTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	QuaternionTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	QuaternionTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte


	tud_cdc_n_write(COM_PORT_2, QuaternionTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);


	tud_cdc_n_write_flush(COM_PORT_2);


	return e_TRUE;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_GetStreamingState
///
/// Description: Retrieves the current streaming state
///
///
/// Inputs: None
///
///
/// Outputs: QuaternionStreamState
///
///
///////////////////////////////////////////////////////////////
QuaternionStreamState USBComms_GetStreamingState()
{
	return CurrentState;
}
