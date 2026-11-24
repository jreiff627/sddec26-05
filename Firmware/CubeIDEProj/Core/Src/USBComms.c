////////////////////////////////////////
// USB communication implementation
// Handles message receiving and
// and responses
//
//
//
// Initial Design by PZ 2/6/26
////////////////////////////////////////


#include "USBComms.h"
#include <math.h>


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
uint8_t StreamTxBuf[APP_TX_DATA_SIZE];
uint8_t QuaternionTxBuf[APP_TX_DATA_SIZE];
uint8_t ReceiverTxBuf[APP_TX_DATA_SIZE];
uint8_t FlightLogsTxBuf[APP_TX_DATA_SIZE];
uint8_t ERPMTxBuf[APP_TX_DATA_SIZE];
uint8_t RxBuf[APP_RX_DATA_SIZE];
StreamState QuatCurrentState = e_NotStreaming;
StreamState CtrlrCurrentState = e_NotStreaming;
StreamState FlightLogsCurrentState = e_NotStreaming;
StreamState ERPMCurrentState = e_NotStreaming;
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
	uint32_t Len = ((uint32_t)Buf[2] << 24) |
				   ((uint32_t)Buf[3] << 16) |
               	   ((uint32_t)Buf[4] << 8)  |
				   (uint32_t)Buf[5];
	Len += 6;
	if (Len < 8 || Len > sizeof(RxBuf))
	{
	    return e_FALSE;
	}

	//Receiving and Storing Data Helpers
	uint32_t payloadLen = Len - 6 - 2; // remove header (6) and CRC (2)

	char payload[payloadLen + 1];
	for(int i = 0; i < payloadLen; i++)
	{
		payload[i] = Buf[6 + i];
	}
	//Add a null terminator to received payload
	payload[payloadLen] = '\0';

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
	
      			log_write(LOG_INFO, USBC, COMM_CONN, (uint8_t) 1U);
				break;
			}
			
			//-------------------------------- POWER PAGE CASES -------------------------------------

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
				uint16_t data = (uint16_t) atoi(payload);
				set_min_cell_volt(data);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMinCellVoltage", "Done");
				ResponseCmd = e_ResSetMinCellVoltage;
				break;
			}

			case (e_SetWarningCellVoltage):
			{
				//Process Data
				uint16_t data = (uint16_t) atoi(payload);
				set_warning_cell_volt(data);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetWarningCellVoltage", "Done");
				ResponseCmd = e_ResSetWarningCellVoltage;

				break;
			}

			case (e_SetBatteryCapacity):
			{
				//Process Data
				uint16_t data = (uint16_t) atoi(payload);
				set_batt_capacity(data);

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
				esc_telem_t t1, t2, t3, t4;
				bool connected1 = esc_telem_get_motor(1, &t1);
				bool connected2 = esc_telem_get_motor(2, &t2);
				bool connected3 = esc_telem_get_motor(3, &t3);
				bool connected4 = esc_telem_get_motor(4, &t4);

				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "name", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* VoltageJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(VoltageJSON, "VoltMeterSource", "ESC Telemetry");
				cJSON_AddStringToObject(VoltageJSON, "CurrentMeterSource", "Onboard ADC");

				//Create a JSON object for all the numbers to be used
				//Motor 1
				cJSON* JSONValue  = cJSON_CreateNumber(get_min_cell_volt());
				cJSON* JSONValue2 = cJSON_CreateNumber(get_warning_cell_volt());
				cJSON* JSONValue3 = cJSON_CreateNumber(get_batt_capacity());

				//Motor 1
				cJSON* M1VolatageJSONValue = cJSON_CreateNumber(t1.voltage);
				cJSON* M1CurrConsJSONValue = cJSON_CreateNumber(t1.consumption);
				cJSON* M1CurrDrawJSONValue = cJSON_CreateNumber(lroundf(t1.current * 1000.0f));  // A -> mA for GUI

				//Motor 2
				cJSON* M2VolatageJSONValue = cJSON_CreateNumber(t2.voltage);
				cJSON* M2CurrConsJSONValue = cJSON_CreateNumber(t2.consumption);
				cJSON* M2CurrDrawJSONValue = cJSON_CreateNumber(lroundf(t2.current * 1000.0f));  // A -> mA for GUI

				//Motor 3
				cJSON* M3VolatageJSONValue = cJSON_CreateNumber(t3.voltage);
				cJSON* M3CurrConsJSONValue = cJSON_CreateNumber(t3.consumption);
				cJSON* M3CurrDrawJSONValue = cJSON_CreateNumber(lroundf(t3.current * 1000.0f));  // A -> mA for GUI

				//Motor 4
				cJSON* M4VolatageJSONValue = cJSON_CreateNumber(t4.voltage);
				cJSON* M4CurrConsJSONValue = cJSON_CreateNumber(t4.consumption);
				cJSON* M4CurrDrawJSONValue = cJSON_CreateNumber(lroundf(t4.current * 1000.0f));  // A -> mA for GUI

				//Add each number with a name to the JSON that holds all the data
				//Motor 1
				//Battery Side
				cJSON_AddItemToObject(VoltageJSON, "MinCellVoltage1", JSONValue);
				cJSON_AddItemToObject(VoltageJSON, "WarningCellVoltage1", JSONValue2);
				cJSON_AddItemToObject(VoltageJSON, "BatteryCapacity1", JSONValue3);
				//Power State Side
				cJSON_AddBoolToObject  (VoltageJSON, "Connected1",   connected1);
				cJSON_AddItemToObject(VoltageJSON, "BatteryVolt1", M1VolatageJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "mAhUsed1",    M1CurrConsJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "CurrentDraw1", M1CurrDrawJSONValue);

				//Motor 2
				//Power State Side
				cJSON_AddBoolToObject  (VoltageJSON, "Connected2",   connected2);
				cJSON_AddItemToObject(VoltageJSON, "BatteryVolt2", M2VolatageJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "mAhUsed2",    M2CurrConsJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "CurrentDraw2", M2CurrDrawJSONValue);

				//Motor 3
				//Power State Side
				cJSON_AddBoolToObject  (VoltageJSON, "Connected3",   connected3);
				cJSON_AddItemToObject(VoltageJSON, "BatteryVolt3", M3VolatageJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "mAhUsed3",    M3CurrConsJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "CurrentDraw3", M3CurrDrawJSONValue);

				//Motor 4
				//Power State Side
				cJSON_AddBoolToObject  (VoltageJSON, "Connected4",   connected4);
				cJSON_AddItemToObject(VoltageJSON, "BatteryVolt4", M4VolatageJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "mAhUsed4",    M4CurrConsJSONValue);
				cJSON_AddItemToObject(VoltageJSON, "CurrentDraw4", M4CurrDrawJSONValue);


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
			//--------------------------------- END POWER PAGES -------------------------------------

			//--------------------------------- HOME PAGE CASES -------------------------------------
			case(e_GetHomePageData):
			{
				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "HomePage", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* HomeJSON = cJSON_CreateObject();

				//get the initial pilot and drone names
				char * pilotName = get_pilot_name();
				char * droneName = get_drone_name();

				cJSON_AddNumberToObject(HomeJSON, "FirmwareVersion", REVISION);		//FirmwareVersion
				cJSON_AddStringToObject(HomeJSON, "PilotName", pilotName); 			//PilotName
				cJSON_AddStringToObject(HomeJSON, "DroneName", droneName); 			//DroneName

				//add to over-arching JSON object
				cJSON_AddItemToObject(ResponseJSON, "HomePageValues", HomeJSON);
				ResponseCmd = e_ResGetHomePageData;
				break;
			}

			case(e_GetFirmwareVersion):
			{
				char buf[4];
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Firmware", "Version");
				snprintf(buf, sizeof(buf), "%.1f", REVISION);
				cJSON* JSONValue = cJSON_CreateRaw(buf);
				cJSON_AddItemToObject(ResponseJSON, "VersionNumber", JSONValue);
				ResponseCmd = e_ResGetFirmwareVersion;
				break;
			}

			case (e_SetPilotName):
			{
				ResponseJSON = cJSON_CreateObject();
				set_pilot_name(payload, payloadLen);

				cJSON_AddStringToObject(ResponseJSON, "PilotName", "Done");
				ResponseCmd = e_ResSetPilotName;
				break;
			}

			case (e_SetDroneName):
			{
				ResponseJSON = cJSON_CreateObject();
				set_drone_name(payload, payloadLen);

				cJSON_AddStringToObject(ResponseJSON, "DroneName", "Done");
				ResponseCmd = e_ResSetDroneName;
				break;
			}
			//--------------------------------- END HOME PAGES --------------------------------------

			//------------------------------- START MOTOR PAGES -------------------------------------
			case(e_GetMotorPage):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* MotorDirection = cJSON_CreateObject();
				cJSON* Direction = cJSON_CreateNumber(dshot_get_motor_direction());

				cJSON_AddItemToObject(MotorDirection, "Default is 0, Reversed is 1", Direction);
				cJSON_AddItemToObject(ResponseJSON, "Motor Direction", MotorDirection);

				cJSON* ESCMotorFeatures = cJSON_CreateObject();
				cJSON* ESCProtocol = cJSON_CreateObject();
				uint32_t Protocol = dshot_get_type();

				cJSON_AddNumberToObject(ESCProtocol, "DShot150 is 0, DShot300 is 1, DShot600 is 2", Protocol);
				cJSON_AddItemToObject(ESCMotorFeatures, "ESC Protocol", ESCProtocol);

				cJSON* MotorStop = cJSON_CreateObject();
				uint32_t MotorStopEnabled = dshot_get_motor_stop();

				cJSON_AddNumberToObject(MotorStop, "Disabled is 0, Enabled is 1", MotorStopEnabled);
				cJSON_AddItemToObject(ESCMotorFeatures, "Motor Stop", MotorStop);

				cJSON* USARTTelemetry = cJSON_CreateObject();
				int USARTTelemetryEnabled = dshot_get_telemetry_enabled();

				cJSON_AddNumberToObject(USARTTelemetry, "Disabled is 0, Enabled is 1", USARTTelemetryEnabled);
				cJSON_AddItemToObject(ESCMotorFeatures, "Separate Telemetry Wire", USARTTelemetry);

				cJSON* MotorIdle = cJSON_CreateNumber(dshot_get_idle_percentage());

				cJSON_AddItemToObject(ESCMotorFeatures, "Motor Idle Percentage", MotorIdle);
				cJSON_AddItemToObject(ResponseJSON, "ESC / Motor Features", ESCMotorFeatures);

				// TODO
				// I have no idea how to tell if it needs to be rearmed
				cJSON* MotorControl = cJSON_CreateObject();
				cJSON* MotorControlEnabled = cJSON_CreateNumber(dshot_get_armed());

				cJSON_AddItemToObject(MotorControl, "Disabled is 0, Enabled is 1 (You cannot edit any other parts of the page until this is enabled)", MotorControlEnabled);
				cJSON_AddItemToObject(ResponseJSON, "Motor Control Enable", 0); //MotorControl);

				cJSON* MotorOutputs = cJSON_CreateObject();
				cJSON* Motor1 = cJSON_CreateNumber(dshot_get_motor_one_throttle_value());
				cJSON* Motor2 = cJSON_CreateNumber(dshot_get_motor_two_throttle_value());
				cJSON* Motor3 = cJSON_CreateNumber(dshot_get_motor_three_throttle_value());
				cJSON* Motor4 = cJSON_CreateNumber(dshot_get_motor_four_throttle_value());
				cJSON* Master = cJSON_CreateNumber(dshot_get_master_throttle_value());

				cJSON_AddItemToObject(MotorOutputs, "This is a throttle value between 48 and 2048)", Motor1);
				cJSON_AddItemToObject(MotorOutputs, "This is a throttle value between 48 and 2048)", Motor2);
				cJSON_AddItemToObject(MotorOutputs, "This is a throttle value between 48 and 2048)", Motor3);
				cJSON_AddItemToObject(MotorOutputs, "This is a throttle value between 48 and 2048)", Motor4);
				cJSON_AddItemToObject(MotorOutputs, "This is a throttle value between 48 and 2048)", Master);
				cJSON_AddItemToObject(ResponseJSON, "Motor Outputs", MotorOutputs);


				ResponseCmd = e_ResGetMotorPage;
				break;
			}

			case(e_SetDShotSpeed):
			{
				// Set the DShot speed that updates the max PID loop frequency
				int data = atoi(payload);
				dshot_type_e DShotSpeed = (dshot_type_e)data;
				dshot_set_type(DShotSpeed);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetDShotSpeed", "Done");
				ResponseCmd = e_ResSetDShotSpeed;
				break;
			}

			case(e_SetMotorStop):
			{
				switch_motor_stop_enabled(MTRSTP_ENABLED);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorStop", "Done");
				ResponseCmd = e_ResSetMotorStop;
				break;
			}

			case(e_ReleaseMotorStop):
			{
				switch_motor_stop_enabled(MTRSTP_DISABLED);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ReleaseMotorStop", "Done");
				ResponseCmd = e_ResSetMotorStop;
				break;
			}

			case(e_SetUARTTelemetryLineEnabled):
			{
				enable_UART_telemetry();

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetUARTTelemetryLineEnabled", "Done");
				ResponseCmd = e_ResSetUARTTelemetryLineEnabled;
				break;
			}

			case(e_SetUARTTelemetryLineDisabled):
			{
				disable_UART_telemetry();

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetUARTTelemetryLineDisabled", "Done");
				ResponseCmd = e_ResSetUARTTelemetryLineDisabled;
				break;
			}

			case(e_SetMotorIdleValue):
			{
				// Get the throttle value sent from software and set it as the idle throttle percentage
				float idle_percentage = atof(payload);
				dshot_set_idle_motor_value(idle_percentage);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorIdleValue", "Done");
				ResponseCmd = e_ResSetMotorIdleValue;
				break;
			}

			case(e_SetMotorsReversed):
			{
				switch_motor_direction();

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorsReversed", "Done");
				ResponseCmd = e_ResSetMotorsReversed;
				break;
			}

			case(e_SetMotorsDefault):
			{
				switch_motor_direction();

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorsDefault", "Done");
				ResponseCmd = e_ResSetMotorsDefault;
				break;
			}

			case(e_SetMotorOneThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor one
				int data = atoi(payload);
				uint16_t motor_value = (uint16_t)data;
				MotorCmd_t queue_motor_value = { .idx = 0, .value = motor_value };

				// if the throttle value is less than or equal to the idle throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					dshot_switch_idle_motor_one(IDLE_ENABLED);
				}

				// otherwise, set the throttle value
				else
				{
					// if the throttle value is greater than the max throttle value, set to the max throttle value
					if(motor_value > DSHOT_MAX_THROTTLE)
					{
						motor_value = DSHOT_MAX_THROTTLE;
					}

					dshot_switch_idle_motor_one(IDLE_DISABLED);
					dshot_switch_usb_motor_one(USB_MTR_ENABLED);
					osMessageQueuePut(DShotWrite_QueueHandle, &queue_motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorOneThrottle", "Done");
				ResponseCmd = e_ResSetMotorOneThrottle;
				break;
			}

			case(e_SetMotorTwoThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor two
				int data = atoi(payload);
				uint16_t motor_value = (uint16_t)data;
				MotorCmd_t queue_motor_value = { .idx = 1, .value = motor_value };

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					dshot_switch_idle_motor_two(IDLE_ENABLED);
				}

				// otherwise, set the throttle value
				else
				{
					// if the throttle value is greater than the max throttle value, set to the max throttle value
					if(motor_value > DSHOT_MAX_THROTTLE)
					{
						motor_value = DSHOT_MAX_THROTTLE;
					}

					dshot_switch_idle_motor_two(IDLE_DISABLED);
					dshot_switch_usb_motor_two(USB_MTR_ENABLED);
					osMessageQueuePut(DShotWrite_QueueHandle, &queue_motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorTwoThrottle", "Done");
				ResponseCmd = e_ResSetMotorTwoThrottle;
				break;
			}

			case(e_SetMotorThreeThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor three
				int data = atoi(payload);
				uint16_t motor_value = (uint16_t)data;
				MotorCmd_t queue_motor_value = { .idx = 2, .value = motor_value };

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					dshot_switch_idle_motor_three(IDLE_ENABLED);
				}

				// otherwise, set the throttle value
				else
				{
					// if the throttle value is greater than the max throttle value, set to the max throttle value
					if(motor_value > DSHOT_MAX_THROTTLE)
					{
						motor_value = DSHOT_MAX_THROTTLE;
					}

					dshot_switch_idle_motor_three(IDLE_DISABLED);
					dshot_switch_usb_motor_three(USB_MTR_ENABLED);
					osMessageQueuePut(DShotWrite_QueueHandle, &queue_motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorThreeThrottle", "Done");
				ResponseCmd = e_ResSetMotorThreeThrottle;
				break;
			}

			case(e_SetMotorFourThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor four
				int data = atoi(payload);
				uint16_t motor_value = (uint16_t)data;
				MotorCmd_t queue_motor_value = { .idx = 3, .value = motor_value };

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					dshot_switch_idle_motor_four(IDLE_ENABLED);
				}

				// otherwise, set the throttle value
				else
				{
					// if the throttle value is greater than the max throttle value, set to the max throttle value
					if(motor_value > DSHOT_MAX_THROTTLE)
					{
						motor_value = DSHOT_MAX_THROTTLE;
					}

					dshot_switch_idle_motor_four(IDLE_DISABLED);
					dshot_switch_usb_motor_four(USB_MTR_ENABLED);
					osMessageQueuePut(DShotWrite_QueueHandle, &queue_motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorFourThrottle", "Done");
				ResponseCmd = e_ResSetMotorFourThrottle;
				break;
			}

			case(e_SetMasterThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motors
				int data = atoi(payload);
				uint16_t motor_value = (uint16_t)data;
				MotorCmd_t queue_motor_value = { .idx = MOTOR_IDX_ALL, .value = motor_value };

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					dshot_switch_idle_motors(IDLE_ENABLED);
				}

				// otherwise, set the throttle value
				else
				{
					// if the throttle value is greater than the max throttle value, set to the max throttle value
					if(motor_value > DSHOT_MAX_THROTTLE)
					{
						motor_value = DSHOT_MAX_THROTTLE;
					}

					dshot_switch_idle_motors(IDLE_DISABLED);
					dshot_switch_usb_motors(USB_MTR_ENABLED);
					osMessageQueuePut(DShotWrite_QueueHandle, &queue_motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMasterThrottle", "Done");
				ResponseCmd = e_ResSetMasterThrottle;
				break;
			}

			case(e_SetMotorControlEnable):
			{
				// arm the drone
				osSemaphoreRelease(ArmSemHandle);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorControlEnable", "Done");
				ResponseCmd = e_ResSetMotorControlEnable;
				break;
			}

			case(e_SetMotorControlDisable):
			{
				// TODO
				// send zero ?
				osSemaphoreRelease(ZeroThrottleSemHandle);
				dshot_switch_usb_motors(USB_MTR_DISABLED);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorControlDisable", "Done");
				ResponseCmd = e_ResSetMotorControlDisable;
				break;
			}
			//--------------------------------- END MOTOR PAGES ------------------------------------------
			
			// -------------------------------- SETUP AND PORT PAGE START --------------------------------
			case(e_GetSetupPortPageData):
			{
				char i2cStr[128] = "";
				char spiStr[64] = "";
				char uartStr[64] = "";
				char angle_mode[10] = "";

				//Check Barometer chip
//				switch ( ENS220_checkChipID() )
//				{
//					case 1:
//					{
//						strcat(i2cStr, "BAR - ENS220, ");
//						break;
//					}
//					case -1:
//					{
//						strcat(i2cStr, "BAR - Unknown chip ID, ");
//						break;
//					}
//					default:
//					{
//						strcat(i2cStr, "BAR - Disconnected, ");
//						break;
//					}
//				}
				switch ( DPS368_checkChipID() )
				{
					case 1:
					{
						strcat(i2cStr, "BAR - DPS368, ");
						break;
					}
					case -1:
					{
						strcat(i2cStr, "BAR - Unknown chip ID, ");
						break;
					}
					default:
					{
						strcat(i2cStr, "BAR - Disconnected, ");
						break;
					}
				}

				//Check IMU chip
				switch ( ICM40609_checkChipID() )
				{
					case 1: 
					{						
				    	strcat(spiStr, "IMU - ICM40609");
						break;
					}
					case -1:
					{
						strcat(spiStr, "IMU - Unknown chip ID");
						break;
					}
					default:
					{
						strcat(spiStr, "IMU - Disconnected");
						break;
					}
				}

				//Check ExpressLRS chip
				switch ( crsf_check_chip() )
				{
					case 1: 
					{						
				    	strcat(uartStr, "ELRS - ESP8285");
						break;
					}
					default:
					{
						strcat(uartStr, "ELRS - Disconnected");
						break;
					}
				}

				//Check Magnetometer chip
				switch ( MMC5983MA_checkChipID() )
				{
					case 1: 
					{
						strcat(i2cStr, "MAG - MMC5983MA");
						break;
					}
					case -1:
					{
						strcat(i2cStr, "MAG - Unknown chip ID");
						break;
					}
					default:
					{
						strcat(i2cStr, "MAG - Disconnected");
						break;
					}
				}
					
				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetupPortPageValues", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* SetupPortnJSON = cJSON_CreateObject();

				//get FC Info
				float heading = MMC5983MA_getHeading();
				getAngleMode(angle_mode);

				cJSON_AddStringToObject(SetupPortnJSON, "I2CPorts", i2cStr);
				cJSON_AddStringToObject(SetupPortnJSON, "SPIPorts", spiStr);
				cJSON_AddStringToObject(SetupPortnJSON, "UARTPorts", uartStr);
				cJSON_AddNumberToObject(SetupPortnJSON, "Heading", heading);
				cJSON_AddStringToObject(SetupPortnJSON, "Angle Mode", angle_mode);
				//cJSON_AddItemToObject(SetupPortnJSON, "BattVolt", JSONValue); // FIXME DUMMY DATA
				//cJSON_AddItemToObject(SetupPortnJSON, "CurrDrawn", JSONValue2); // FIXME DUMMY DATA
				cJSON_AddNumberToObject(SetupPortnJSON, "FirmwareVersion", REVISION);

				//add to over-arching JSON object
				cJSON_AddItemToObject(ResponseJSON, "SetupPortPageValues", SetupPortnJSON);
				ResponseCmd = e_ResGetSetupPortPageData;
				break;

			}


			case(e_SetAccelCal):
			{
			    resetQuatFlag = 1;

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ResetCalToDefault", "Done");
				ResponseCmd = e_ResSetResetCalToDefault;
				break;
			}


			case(e_SetGyroCal):
			{
			    resetQuatFlag = 1;

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ResetCalToDefault", "Done");
				ResponseCmd = e_ResSetResetCalToDefault;
				break;
			}


			case(e_SetMagCal):
			{
			    resetQuatFlag = 1;

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ResetCalToDefault", "Done");
				ResponseCmd = e_ResSetResetCalToDefault;
				break;
			}


			case(e_SetResetCalToDefault):
			{
			    resetQuatFlag = 1;

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ResetCalToDefault", "Done");
				ResponseCmd = e_ResSetResetCalToDefault;
				break;
			}

			case(e_SetAngleMode):
			{
				// Get the angle mode sent from software from the buffer, 
				// and set the quaternions to either radians or degrees
				int type = atoi(payload);
				setAngleMode(type);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetAngleMode", "Done");
				ResponseCmd = e_ResSetAngleMode;
				break;
			}

			// -------------------------------- SETUP AND PORT PAGE END --------------------------------


			case(e_StartQuaternionStream):
			{
				QuatCurrentState = e_Streaming;
				osSemaphoreRelease(QuaternioSemHandle);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Started", "True");
				ResponseCmd = e_ResStartQuaternionStream;
				tud_cdc_n_write_flush(1);

				log_write(LOG_INFO, QUATERNION, QUAT_STREAM, (uint8_t) 1U);
				break;
			}

			case(e_StopQuaternionStream):
			{
				QuatCurrentState = e_NotStreaming;
				tud_cdc_n_write_flush(1);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Stopped", "True");
				ResponseCmd = e_ResStopQuaternionStream;

				log_write(LOG_INFO, QUATERNION, QUAT_STREAM, (uint8_t) 0U);
				break;
			}

			case(e_StartReceiverStream):
			{
				CtrlrCurrentState = e_Streaming;
				osSemaphoreRelease(ReceiverSemHandle);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Started", "True");
				ResponseCmd = e_ResStartReceiverStream;
				tud_cdc_n_write_flush(1);

				log_write(LOG_INFO, ELRS, ELRS_STREAM, (uint8_t) 1U);
				break;
			}

			case(e_StopReceiverStream):
			{
				CtrlrCurrentState = e_NotStreaming;
				tud_cdc_n_write_flush(1);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Stopped", "True");
				ResponseCmd = e_ResStopReceiverStream;

				log_write(LOG_INFO, ELRS, ELRS_STREAM, (uint8_t) 0U);
				break;
			}

			case(e_StartFlightLogStream):
			{
				FlightLogsCurrentState = e_Streaming;
				osSemaphoreRelease(LogSemHandle);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Started", "True");
				ResponseCmd = e_ResStartFlightLogStream;
				tud_cdc_n_write_flush(1);
				break;
			}

			case(e_StopFlightLogStream):
			{
				FlightLogsCurrentState = e_NotStreaming;
				tud_cdc_n_write_flush(1);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Stopped", "True");
				ResponseCmd = e_ResStopFlightLogStream;
				break;
			}

			case(e_StartERPMStream):
			{
				ERPMCurrentState = e_Streaming;
				osSemaphoreRelease(ErpmSemHandle); 
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Started", "True");
				ResponseCmd = e_ResStartERPMStream;
				tud_cdc_n_write_flush(1);
				break;
			}

			case(e_StopERPMStream):
			{
				ERPMCurrentState = e_NotStreaming;
				tud_cdc_n_write_flush(1);
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Stopped", "True");
				ResponseCmd = e_ResStopERPMStream;
				break;
			}

			// ----------------------------------- RECEIVER PAGE START -----------------------------------

			case(e_GetReceiverPage):
			{					
				//create the over-arching JSON object
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "ReceiverPageValues", "Initial Values");

				//create the JSON object that will hold all the data
				cJSON* ReceiverJSON = cJSON_CreateObject();

				char uartStr[64] = "";

				//Check ExpressLRS chip
				switch ( crsf_check_chip() )
				{
					case 1: 
					{						
				    	strcat(uartStr, "Connected");
						break;
					}
					default:
					{
						strcat(uartStr, "Disconnected");
						break;
					}
				}

				int stickMin = get_stick_min();
				int stickMax = get_stick_max();
				int stickCenter = get_stick_center();

				cJSON_AddStringToObject(ReceiverJSON, "Receiver Status", uartStr);
				cJSON_AddStringToObject(ReceiverJSON, "Receiver Protocol", "ExpressLRS");

				cJSON_AddStringToObject(ReceiverJSON, "Receiver Protocol", "ExpressLRS");
				cJSON_AddStringToObject(ReceiverJSON, "Serial Receiver Protocol", "CRSF");
				cJSON_AddNumberToObject(ReceiverJSON, "Stick Min", stickMin);
				cJSON_AddNumberToObject(ReceiverJSON, "Stick Center", stickCenter);
				cJSON_AddNumberToObject(ReceiverJSON, "Stick Max", stickMax);

				//add to over-arching JSON object
				cJSON_AddItemToObject(ResponseJSON, "ReceiverValues", ReceiverJSON);
				ResponseCmd = e_ResGetReceiverPage;
				break;
			}

			case(e_SetStickMin):
			{
				int data = atoi(payload);
				set_stick_min(data);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetStickMin", "Done");
				ResponseCmd = e_ResSetStickMin;
				break;
			}

			case(e_SetStickCenter):
			{
				int data = atoi(payload);
				set_stick_center(data);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetStickCenter", "Done");
				ResponseCmd = e_ResSetStickCenter;
				break;
			}

			case(e_SetStickMax):
			{
				int data = atoi(payload);
				set_stick_max(data);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetStickMax", "Done");
				ResponseCmd = e_ResSetStickMax;
				break;
			}

			// ----------------------------------- RECEIVER PAGE END -----------------------------------

			// ----------------------------------- FLIGHT LOGS START -----------------------------------

			case(e_GetFlightLogsSize):
			{
				uint32_t current_usage = get_log_usage();
				uint32_t total_size = get_total_log_size();

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddNumberToObject(ResponseJSON, "Current Usage (in bytes)", current_usage);
				cJSON_AddNumberToObject(ResponseJSON, "Total (in bytes)", total_size);
				ResponseCmd = e_ResGetFlightLogsSize;
				break;
			}

			case(e_ClearFlightLogs):
			{
				osSemaphoreRelease(ClearSemHandle);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Clear Flight Logs", "Done");
				ResponseCmd = e_ResClearFlightLogs;
				break;
			}

			//--------------------------------- Firmware Unit test Cases -------------------------------------
			case(e_GetUnitTests):
			{
				ResponseJSON = SensorUnitTests_RunAll(payloadLen ? payload : "Sensor unit test");
				ResponseCmd = e_ResGetUnitTests;
				break;

				break;
			}

			default:
			{
				ResponseCmd = e_ErrorUknownCommand;
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Error", "Unknown CMD");
				log_write(LOG_INFO, USBC, COMM_INVALID_PKT_COM_1, (uint8_t) e_ErrorUknownCommand);
			}
		}
	}
	else
	{
		ResponseCmd = e_CRCFailure;
		ResponseJSON = cJSON_CreateObject();
    	cJSON_AddStringToObject(ResponseJSON, "Error", "CRC Failure");
		log_write(LOG_INFO, USBC, COMM_INVALID_CRC_COM_1, (uint8_t) e_CRCFailure);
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
	uint32_t Len = ((uint32_t)Buf[2] << 24) | ((uint32_t)Buf[3] << 16) |
    ((uint32_t)Buf[4] << 8)  |  (uint32_t)Buf[5];
	Len += 6;
	if (Len < 8 || Len > sizeof(RxBuf))
	{
		return e_FALSE;
	}

	CRC_Check = CRC_crc16_ccitt(Buf, Len - 2);

	if(CRC_Check == (((uint16_t)Buf[Len -2] << 8) | Buf[Len - 1]))
	{

		switch(cmd)
		{
			case(e_GetStreamingConnection):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Connected", "True");
				ResponseCmd = e_ResGetStreamingConnection;
				break;
			}


			default:
			{
				ResponseCmd = e_ErrorUknownCommand;
				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "Error", "Unknown CMD");
				log_write(LOG_INFO, USBC, COMM_INVALID_PKT_COM_2, (uint8_t) e_ErrorUknownCommand);
			}

		}

	}
	else
	{
	    ResponseCmd = e_CRCFailure;
	    ResponseJSON = cJSON_CreateObject();
	    cJSON_AddStringToObject(ResponseJSON, "Error", "CRC Failure");
		log_write(LOG_INFO, USBC, COMM_INVALID_CRC_COM_2, (uint8_t) e_CRCFailure);
	}

	//clear the transmit buffer before filling
	memset(StreamTxBuf, 0, sizeof(StreamTxBuf));

	//Load the command header for the response
	StreamTxBuf[0] = (uint8_t)(ResponseCmd >> 8);
	StreamTxBuf[1] = (uint8_t)(ResponseCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	StreamTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	StreamTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	StreamTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	StreamTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&StreamTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(StreamTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	StreamTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	StreamTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte

	//transmit the response
	tud_cdc_n_write(COM_PORT_2, StreamTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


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
	StreamingResponseMessageType QuaternionCmd = e_ResQuaternionData;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint32_t TransmissionLength = 0u;

	//clear the transmit buffer before filling
	memset(QuaternionTxBuf, 0, sizeof(QuaternionTxBuf));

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
/// Function: USBComms_SendReceiverData
///
/// Description:Function to load the receiver buffer to be sent out
///
///
/// Inputs: cJSON* ResponseJSON
///
///
/// Outputs: Boolean
///
///
///////////////////////////////////////////////////////////////
BOOL USBComms_SendReceiverData(cJSON *ResponseJSON)
{
	StreamingResponseMessageType ReceiverCmd = e_ResReceiverData;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint32_t TransmissionLength = 0u;

	//clear the transmit buffer before filling
	memset(ReceiverTxBuf, 0, sizeof(ReceiverTxBuf));

	//Load the command header for the response
	ReceiverTxBuf[0] = (uint8_t)(ReceiverCmd >> 8);
	ReceiverTxBuf[1] = (uint8_t)(ReceiverCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	ReceiverTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	ReceiverTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	ReceiverTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	ReceiverTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&ReceiverTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(ReceiverTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	ReceiverTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	ReceiverTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte


	tud_cdc_n_write(COM_PORT_2, ReceiverTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);


	tud_cdc_n_write_flush(COM_PORT_2);


	return e_TRUE;
}

//////////////////////////////////////////////////////////////
/// Function: USBComms_SendFlightLogs
///
/// Description:Function to load the flight log buffer to be 
/// sent out
///
/// Inputs: cJSON* ResponseJSON
///
///
/// Outputs: Boolean
///
///
///////////////////////////////////////////////////////////////
BOOL USBComms_SendFlightLogs(cJSON *ResponseJSON)
{
	StreamingResponseMessageType FlightLogsCmd = e_ResFlightLogs;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint32_t TransmissionLength = 0u;

	//clear the transmit buffer before filling
	memset(FlightLogsTxBuf, 0, sizeof(FlightLogsTxBuf));

	//Load the command header for the response
	FlightLogsTxBuf[0] = (uint8_t)(FlightLogsCmd >> 8);
	FlightLogsTxBuf[1] = (uint8_t)(FlightLogsCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	FlightLogsTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	FlightLogsTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	FlightLogsTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	FlightLogsTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&FlightLogsTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(FlightLogsTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	FlightLogsTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	FlightLogsTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte


	tud_cdc_n_write(COM_PORT_2, FlightLogsTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);


	tud_cdc_n_write_flush(COM_PORT_2);


	return e_TRUE;
}

//////////////////////////////////////////////////////////////
/// Function: USBComms_SendERPM
///
/// Description:Function to load the ERPM buffer to be sent
/// out
///
/// Inputs: cJSON* ResponseJSON
///
///
/// Outputs: Boolean
///
///
///////////////////////////////////////////////////////////////
BOOL USBComms_SendERPM(cJSON *ResponseJSON)
{
	StreamingResponseMessageType ERPMCmd = e_ResERPMData;
	char *JSONAsString;
	size_t JSONLen;
	uint16_t CRC_Calculation = 0u;
	uint32_t TransmissionLength = 0u;

	//clear the transmit buffer before filling
	memset(ERPMTxBuf, 0, sizeof(ERPMTxBuf));

	//Load the command header for the response
	ERPMTxBuf[0] = (uint8_t)(ERPMCmd >> 8);
	ERPMTxBuf[1] = (uint8_t)(ERPMCmd & 0xFF);

	//turn the JSON into a string that we can send
	JSONAsString = cJSON_Print(ResponseJSON);
	JSONLen = strlen(JSONAsString);

	//Add the transmission size of the packet minus the header and this length data
	TransmissionLength = JSONLen + SIZE_OF_CRC_IN_BYTES;
	ERPMTxBuf[2] = (uint8_t)((TransmissionLength >> 24) & 0xFF);
	ERPMTxBuf[3] = (uint8_t)((TransmissionLength >> 16) & 0xFF);
	ERPMTxBuf[4] = (uint8_t)((TransmissionLength >> 8) & 0xFF);
	ERPMTxBuf[5] = (uint8_t)(TransmissionLength & 0xFF);

	//Copy over the JSON to the buffer

	memcpy(&ERPMTxBuf[6], JSONAsString, JSONLen);

	CRC_Calculation = CRC_crc16_ccitt(ERPMTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES);
	ERPMTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES] = (uint8_t)((CRC_Calculation >> 8) & 0xFF); //upper byte
	ERPMTxBuf[JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 1] = (CRC_Calculation & 0xFF); //lower byte


	tud_cdc_n_write(COM_PORT_2, ERPMTxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES + 2);


	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);


	tud_cdc_n_write_flush(COM_PORT_2);


	return e_TRUE;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_GetQuatStreamingState
///
/// Description: Retrieves the current streaming state
///
///
/// Inputs: None
///
///
/// Outputs: StreamState
///
///
///////////////////////////////////////////////////////////////
StreamState USBComms_GetQuatStreamingState()
{
	return QuatCurrentState;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_GetCtrlrStreamingState
///
/// Description: Retrieves the current streaming state
///
///
/// Inputs: None
///
///
/// Outputs: StreamState
///
///
///////////////////////////////////////////////////////////////
StreamState USBComms_GetCtrlrStreamingState()
{
	return CtrlrCurrentState;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_GetFlightLogsStreamingState
///
/// Description: Retrieves the current streaming state
///
///
/// Inputs: None
///
///
/// Outputs: StreamState
///
///
///////////////////////////////////////////////////////////////
StreamState USBComms_GetFlightLogsStreamingState()
{
	return FlightLogsCurrentState;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_GetERPMStreamingState
///
/// Description: Retrieves the current streaming state
///
///
/// Inputs: None
///
///
/// Outputs: StreamState
///
///
///////////////////////////////////////////////////////////////
StreamState USBComms_GetERPMStreamingState()
{
	return ERPMCurrentState;
}


//////////////////////////////////////////////////////////////
/// Function: USBComms_SetFlightLogsStreamingState
///
/// Description: Sets the current streaming state
///
///
/// Inputs: StreamState
///
///
/// Outputs: None
///
///
///////////////////////////////////////////////////////////////
void USBComms_SetFlightLogsStreamingState( StreamState state )
{
	FlightLogsCurrentState = state;
}


//////////////////////////////////////////////////////////////
/// Function: SendStreamEnd
///
/// Description: Sends the end of the stream
///
///
/// Inputs: total number of packets & status
///
///
/// Outputs: None
///
///
///////////////////////////////////////////////////////////////
void SendStreamEnd(uint32_t total_packets, int status)
{
    cJSON *end = cJSON_CreateObject();
    cJSON_AddStringToObject(end, "name",   "Flight Log Dump");
    cJSON_AddBoolToObject  (end, "done",   cJSON_True);
    cJSON_AddNumberToObject(end, "total",  total_packets);
	// 0 means exited as expected
	// negative number means the was a read packet error
    cJSON_AddNumberToObject(end, "status", status);
    USBComms_SendFlightLogs(end);
}
