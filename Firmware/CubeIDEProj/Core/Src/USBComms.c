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
	uint16_t CRC_Calculation = 0u;
	uint16_t CRC_Check = 0u;
	uint32_t TransmissionLength = 0u;


	CRC_Check = CRC_crc16_ccitt(Buf, *Len - 2);

//	if(CRC_Check == (((uint16_t)Buf[*Len -2] << 8) | Buf[*Len - 1]))
//	{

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

			case(e_GetConfigPageData):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* SystemConfig = cJSON_CreateObject();
				cJSON* PIDLoopFreq = cJSON_CreateObject();
				cJSON* Freq = cJSON_CreateNumber(dshot_get_max_pid_loop_frequency());

				// TODO
				// Figure out where to actually use this value
				cJSON_AddItemToObject(PIDLoopFreq, "Frequency", Freq);
				cJSON_AddItemToObject(SystemConfig, "PID Loop Frequency", PIDLoopFreq);
				cJSON_AddItemToObject(ResponseJSON, "System Configuration", SystemConfig);

				ResponseCmd = e_ResGetConfigPageData;
				break;
			}

			case(e_GetMaxPIDLoopUpdateFreq ):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* PIDLoopFreq = cJSON_CreateObject();
				cJSON* JSONValue = cJSON_CreateNumber(dshot_get_max_pid_loop_frequency());

				cJSON_AddItemToObject(PIDLoopFreq, "Frequency", JSONValue);

				cJSON_AddItemToObject(ResponseJSON, "PID Loop Frequency", PIDLoopFreq);
				ResponseCmd = e_ResGetMaxPIDLoopUpdateFreq;
				break;
			}

			case(e_GetMotorPage):
			{
				ResponseJSON = cJSON_CreateObject();
				cJSON* MotorDirection = cJSON_CreateObject();
				cJSON* Direction = cJSON_CreateNumber(dshot_get_motor_direction());

				cJSON_AddItemToObject(MotorDirection, "Default is 0, Reversed is 1", Direction);
				cJSON_AddItemToObject(ResponseJSON, "Motor Direction", MotorDirection);

				cJSON* ESCMotorFeatures = cJSON_CreateObject();
				cJSON* ESCProtocol = cJSON_CreateObject();
				cJSON* Protocol = cJSON_CreateNumber(dshot_get_type());

				cJSON_AddItemToObject(ESCProtocol, "DShot150 is 0, DShot300 is 1, DShot600 is 2", Protocol);
				cJSON_AddItemToObject(ESCMotorFeatures, "ESC Protocol", ESCProtocol);

				cJSON* MotorStop = cJSON_CreateObject();
				cJSON* MotorStopEnabled = cJSON_CreateNumber(dshot_get_motor_stop());

				cJSON_AddItemToObject(MotorStop, "Disabled is 0, Enabled is 1, Mixed is 2", MotorStopEnabled);
				cJSON_AddItemToObject(ESCMotorFeatures, "Motor Stop", MotorStop);
				// if different motors are idle, or being stopped, list them
				if(dshot_get_motor_stop() == MTRSTP_MIXED)
				{
					cJSON* MotorStopOneEnabled = cJSON_CreateNumber(dshot_get_motor_one_stop());
					cJSON* MotorStopTwoEnabled = cJSON_CreateNumber(dshot_get_motor_two_stop());
					cJSON* MotorStopThreeEnabled = cJSON_CreateNumber(dshot_get_motor_three_stop());
					cJSON* MotorStopFourEnabled = cJSON_CreateNumber(dshot_get_motor_four_stop());

					cJSON_AddItemToObject(MotorStop, "Motor 1: Disabled is 0, Enabled is 1", MotorStopOneEnabled);
					cJSON_AddItemToObject(MotorStop, "Motor 2: Disabled is 0, Enabled is 1", MotorStopTwoEnabled);
					cJSON_AddItemToObject(MotorStop, "Motor 3: Disabled is 0, Enabled is 1", MotorStopThreeEnabled);
					cJSON_AddItemToObject(MotorStop, "Motor 4: Disabled is 0, Enabled is 1", MotorStopFourEnabled);
				}

				cJSON* USARTTelemetry = cJSON_CreateObject();
				cJSON* USARTTelemetryEnabled = cJSON_CreateNumber(0);

				cJSON_AddItemToObject(USARTTelemetry, "Disabled is 0, Enabled is 1", USARTTelemetryEnabled);
				cJSON_AddItemToObject(ESCMotorFeatures, "Separate Telemetry Wire", USARTTelemetry);

				cJSON* BidirectionalDShot = cJSON_CreateObject();
				cJSON* BidirectionalDShotEnabled = cJSON_CreateNumber(0);

				cJSON_AddItemToObject(BidirectionalDShot, "Disabled is 0, Enabled is 1", BidirectionalDShotEnabled);
				cJSON_AddItemToObject(ESCMotorFeatures, "Bidirectional DShot", BidirectionalDShot);

				cJSON* MotorPoles = cJSON_CreateObject();
				cJSON* PoleNumber = cJSON_CreateNumber(14);

				cJSON_AddItemToObject(MotorPoles, "This is a completely fake number with no bearing in reality", PoleNumber);
				cJSON_AddItemToObject(ESCMotorFeatures, "Motor Poles", MotorPoles);

				cJSON* MotorIdle = cJSON_CreateObject();
				cJSON* MotorIdlePercentage = cJSON_CreateObject();
				cJSON* IdlePercentage = cJSON_CreateNumber(dshot_get_idle_percentage());
				cJSON* MotorIdleValue = cJSON_CreateObject();
				cJSON* IdleValue = cJSON_CreateNumber(dshot_get_idle_motor_value());

				cJSON_AddItemToObject(MotorIdlePercentage, "This is a percentage", IdlePercentage);
				cJSON_AddItemToObject(MotorIdleValue, "This is a throttle value", IdleValue);
				cJSON_AddItemToObject(MotorIdle, "Motor Idle Percentage", MotorIdlePercentage);
				cJSON_AddItemToObject(MotorIdle, "Motor Idle Value", MotorIdleValue);
				cJSON_AddItemToObject(ESCMotorFeatures, "Motor Idle", MotorIdle);
				cJSON_AddItemToObject(ResponseJSON, "ESC / Motor Features", ESCMotorFeatures);

				// TODO
				// I have no idea how to tell if it needs to be rearmed
				cJSON* MotorControl = cJSON_CreateObject();
				cJSON* MotorControlEnabled = cJSON_CreateNumber(dshot_get_armed());

				cJSON_AddItemToObject(MotorControl, "Disabled is 0, Enabled is 1 (You cannot edit any other parts of the page until this is enabled)", MotorControlEnabled);
				cJSON_AddItemToObject(ResponseJSON, "Motor Control Enable", MotorControl);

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
				uint8_t* data = &Buf[6];
				dshot_type_e DShotSpeed = (dshot_type_e)data[0];
				dshot_set_type(DShotSpeed);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetDShotSpeed", "Done");
				ResponseCmd = e_ResSetDShotSpeed;
				break;
			}

			case(e_SetMotorStop):
			{
				// if the motor stop is currently disabled or mixed, enable it and send zero throttle
				if (dshot_get_motor_stop() == MTRSTP_DISABLED || dshot_get_motor_stop() == MTRSTP_MIXED)
				{
					switch_motor_stop_enabled(MTRSTP_ENABLED);
				}
				osSemaphoreRelease(ZeroThrottleSemHandle);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorStop", "Done");
				ResponseCmd = e_ResSetMotorStop;
				break;
			}

			case(e_ReleaseMotorStop):
			{
				// if the motor stop is currently enabled or mixed, disable it and idle the throttle
				if (dshot_get_motor_stop() == MTRSTP_ENABLED || dshot_get_motor_stop() == MTRSTP_MIXED)
				{
					switch_motor_stop_enabled(MTRSTP_DISABLED);
				}
				osSemaphoreRelease(IdleMotor1SemHandle);
				osSemaphoreRelease(IdleMotor2SemHandle);
				osSemaphoreRelease(IdleMotor3SemHandle);
				osSemaphoreRelease(IdleMotor4SemHandle);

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
				// Get the throttle value sent from software from the buffer, and set it as the idle throttle value
				uint8_t* data = &Buf[6];
				uint16_t idle_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);
				dshot_set_idle_motor_value(idle_value);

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
				uint8_t* data = &Buf[6];
				uint16_t motor_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 1 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					if (dshot_get_motor_one_stop() == MTRSTP_ENABLED)
					{
						switch_motor_one_stop_enabled();
					}
					osSemaphoreRelease(IdleMotor1SemHandle);
				}

				// otherwise, set the throttle value
				else
				{
					// if the motor stop is currently disabled, enable it so that idle throttle stops
					if (dshot_get_motor_one_stop() == MTRSTP_DISABLED)
					{
						switch_motor_one_stop_enabled();
					}

					osMessageQueuePut(DShotWriteMotor1_QueueHandle, &motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorOneThrottle", "Done");
				ResponseCmd = e_ResSetMotorOneThrottle;
				break;
			}

			case(e_SetMotorTwoThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor two
				uint8_t* data = &Buf[6];
				uint16_t motor_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 2 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					if (dshot_get_motor_two_stop() == MTRSTP_ENABLED)
					{
						switch_motor_two_stop_enabled();
					}
					osSemaphoreRelease(IdleMotor2SemHandle);
				}

				// otherwise, set the throttle value
				else
				{
					// if the motor stop is currently disabled, enable it so that idle throttle stops
					if (dshot_get_motor_two_stop() == MTRSTP_DISABLED)
					{
						switch_motor_two_stop_enabled();
					}

					osMessageQueuePut(DShotWriteMotor2_QueueHandle, &motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorTwoThrottle", "Done");
				ResponseCmd = e_ResSetMotorTwoThrottle;
				break;
			}

			case(e_SetMotorThreeThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor three
				uint8_t* data = &Buf[6];
				uint16_t motor_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 3 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					if (dshot_get_motor_three_stop() == MTRSTP_ENABLED)
					{
						switch_motor_three_stop_enabled();
					}
					osSemaphoreRelease(IdleMotor3SemHandle);
				}

				// otherwise, set the throttle value
				else
				{
					// if the motor stop is currently disabled, enable it so that idle throttle stops
					if (dshot_get_motor_three_stop() == MTRSTP_DISABLED)
					{
						switch_motor_three_stop_enabled();
					}

					osMessageQueuePut(DShotWriteMotor3_QueueHandle, &motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorThreeThrottle", "Done");
				ResponseCmd = e_ResSetMotorThreeThrottle;
				break;
			}

			case(e_SetMotorFourThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motor four
				uint8_t* data = &Buf[6];
				uint16_t motor_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motor 4 to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					if (dshot_get_motor_four_stop() == MTRSTP_ENABLED)
					{
						switch_motor_four_stop_enabled();
					}
					osSemaphoreRelease(IdleMotor4SemHandle);
				}

				// otherwise, set the throttle value
				else
				{
					// if the motor stop is currently disabled, enable it so that idle throttle stops
					if (dshot_get_motor_four_stop() == MTRSTP_DISABLED)
					{
						switch_motor_four_stop_enabled();
					}

					osMessageQueuePut(DShotWriteMotor4_QueueHandle, &motor_value, 0, 0);
				}

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorFourThrottle", "Done");
				ResponseCmd = e_ResSetMotorFourThrottle;
				break;
			}

			case(e_SetMasterThrottle):
			{
				// Get the throttle value sent from software from the buffer, and write it to motors
				uint8_t* data = &Buf[6];
				uint16_t motor_value = ((uint16_t)data[0] << 8) | ((uint16_t)data[1]);

				// if the throttle value is less than or equal to the throttle value, which is the lowest it can go, set the motors to idle
				if(motor_value <= dshot_get_idle_motor_value())
				{
					if (dshot_get_motor_stop() == MTRSTP_ENABLED || dshot_get_motor_stop() == MTRSTP_MIXED)
					{
						switch_motor_stop_enabled(MTRSTP_DISABLED);
					}
					osSemaphoreRelease(IdleMotor1SemHandle);
					osSemaphoreRelease(IdleMotor2SemHandle);
					osSemaphoreRelease(IdleMotor3SemHandle);
					osSemaphoreRelease(IdleMotor4SemHandle);
				}

				// otherwise, set the throttle value
				else
				{
					// if the motor stop is currently disabled, enable it so that idle throttle stops
					if (dshot_get_motor_stop() == MTRSTP_DISABLED || dshot_get_motor_stop() == MTRSTP_MIXED)
					{
						switch_motor_stop_enabled(MTRSTP_ENABLED);
					}

					osMessageQueuePut(DShotWrite_QueueHandle, &motor_value, 0, 0);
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
				// send zero ?
				osSemaphoreRelease(ZeroThrottleSemHandle);

				ResponseJSON = cJSON_CreateObject();
				cJSON_AddStringToObject(ResponseJSON, "SetMotorControlDisable", "Done");
				ResponseCmd = e_ResSetMotorControlDisable;
				break;
			}

			default:
			{
				ResponseCmd = e_ErrorUknownCommand;
			}
		}
//	}
//	else
//	{
//		ResponseCmd = e_CRCFailure;
//	}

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

	//Transmit the response
	while(CDC_Transmit_FS(TxBuf, JSONLen + SIZE_OF_COMMAND_IN_BYTES + SIZE_OF_CRC_IN_BYTES + SIZE_OF_LEN_DATA_IN_BYTES) == USBD_BUSY)
	{
		//wait...
	}

	//Clean up memory
	cJSON_Delete(ResponseJSON);
	free(JSONAsString);


	return e_TRUE;
}
