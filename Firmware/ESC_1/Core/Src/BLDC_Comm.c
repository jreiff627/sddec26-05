#include "BLDC_Comm.h"
#include "Motors.h"


extern UART_HandleTypeDef huart1;

volatile uint8_t g_telem_request = 0u;
static uint8_t s_tx[10];

int BLDC_writeByte_Dummy()
{
	//For sending data
	uint8_t txBuf[2] = {0xA5, 0x5A};

    return (int)HAL_UART_Transmit(&huart1, txBuf, sizeof(txBuf), 5);
}

static uint8_t crc8_kiss(const uint8_t *p, uint8_t n)
{
    uint8_t crc = 0u;
    while (n--)
    {
        crc ^= *p++;
        for (uint8_t i = 0u; i < 8u; i++)
        {
            crc = (crc & 0x80u) ? (uint8_t)((crc << 1) ^ 0x07u) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

void Telem_Service(void)
{
//    if (!g_telem_request)
//    {
//    	return;
//    }
    if (huart1.gState != HAL_UART_STATE_READY)
    { // previous packet still going out
    	return;
    }
    g_telem_request = 0u;

    uint32_t erpm100 = 0u;
    uint32_t p = g_period_filt;                // microseconds per 60 electrical degrees
    if ((g_esc_state == e_MotorCLOSEDLOOP) && (p > 0u))
    {
        erpm100 = 100000UL / p;                // (10,000,000 / p) / 100
        if (erpm100 > 0xFFFFu)
        {
        	erpm100 = 0xFFFFu;
        }
    }

    s_tx[0] = 0x25u;                           // temp - DUMMY DATA FOR TESTING
    s_tx[1] = 0u; s_tx[2] = 0u;                // voltage
    s_tx[3] = 0u; s_tx[4] = 0u;                // current
    s_tx[5] = 0u; s_tx[6] = 0u;                // mAh
    s_tx[7] = (uint8_t)(erpm100 >> 8);
    s_tx[8] = (uint8_t)(erpm100 & 0xFFu);
    s_tx[9] = crc8_kiss(s_tx, 9u);

    HAL_UART_Transmit(&huart1, s_tx, 10u, 5u); // blocking, ~0.87 ms
   // HAL_UART_Transmit_IT(&huart1, s_tx, 10u); //nonblocking
}



