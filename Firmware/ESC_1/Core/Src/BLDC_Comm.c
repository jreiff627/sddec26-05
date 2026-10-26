#include "BLDC_Comm.h"

extern UART_HandleTypeDef huart1;



//int UART_writeByte(uint8_t reg, uint8_t* value)
//{
//	//For sending 1 Byte to a register
//
//    HAL_StatusTypeDef status = HAL_UART_Transmit(&huart1, txBuf, size + 1, HAL_MAX_DELAY);
//    return 0;
//}

int BLDC_writeByte() //FIXME ADD BACK THE INPUTS
{
	//For sending data
	uint8_t txBuf[2] = {0x80, 0x00};

    HAL_StatusTypeDef status = HAL_UART_Transmit(&huart1, txBuf, 3, HAL_MAX_DELAY); //FIXME THE 3 should be size +1
    return 0;
}



