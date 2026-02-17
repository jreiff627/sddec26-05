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

//variables////////////
uint8_t TxBuf[APP_TX_DATA_SIZE]; //size defined from ST driver

//////////////////////////////
// Function to handle the messages
// coming in from USB.
//
// Takes in buffer addr and length
//
// returns a boolean to measure success
/////////////////////////////
BOOL USBComms_MessageHandler(uint8_t* Buf, uint32_t *Len)
{
	//Grabs the first byte, shifts, and grabs the second byte
	uint16_t cmd = ((uint16_t)Buf[0] << 8) | Buf[1];
	ResponseMessageType ResponseCmd;
	cJSON *ResponseJSON;
	char *JSONAsString;
	size_t JSONLen;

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
			break;
		}
		case (e_SetCurrentMeterSource):
		{
			break;
		}

		case (e_SetMinCellVoltage):
		{
			break;
		}

		case (e_SetWarningCellVoltage):
		{
			break;
		}

		case (e_SetBatteryCapacity):
		{
			break;
		}

		case (e_SetCurrentScale):
		{
			break;
		}

		case (e_SetCurrentOffset):
		{
			break;
		}


		default:
		{
			return e_FALSE;
		}
	}

	//Load the command header for the response
	TxBuf[0] = (uint8_t)(ResponseCmd >> 8);
	TxBuf[1] = (uint8_t)(ResponseCmd & 0xFF);

	//turn the JSON into a string that we can send
	//cJSON_PrintPreallocated(ResponseJSON, (char*)&TxBuf[2], sizeof(TxBuf) - SIZE_OF_COMMAND_IN_BYTES, 1);

	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Copy over the JSON to the buffer
	memcpy(&TxBuf[2], JSONAsString, JSONLen);

	//uint32_t len = strlen((char*)&TxBuf[2]) + SIZE_OF_COMMAND_IN_BYTES;

	//Transmit the response
	CDC_Transmit_FS(TxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES);

	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);
	memset(TxBuf, 0, sizeof(TxBuf));

	return e_TRUE;
}
