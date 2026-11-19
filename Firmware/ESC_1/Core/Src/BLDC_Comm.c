#include "BLDC_Comm.h"
#include "Motors.h"


extern UART_HandleTypeDef huart1;
extern ADC_HandleTypeDef hadc1;
extern volatile uint32_t g_tx_calls;
extern volatile uint32_t g_tx_ok;
extern volatile int      g_tx_last;

volatile uint8_t g_telem_request = 0u;
static uint8_t s_tx[10];

volatile uint16_t g_batt_cV  = 0;   // 0.01 V
volatile uint16_t g_curr_cA  = 0;   // 0.01 A
volatile uint16_t g_used_mAh = 0;   // consumption
static uint32_t s_curr_offset = 0;  // raw counts at 0 A
static uint32_t last_ms = 0;
volatile uint16_t dbg_v_raw = 0;
volatile uint16_t dbg_i_raw = 0;
volatile uint16_t dbg_offset = 0;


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
    {
    	// previous packet still going out
    	return;
    }

    //send once per second
    static uint32_t last_ms = 0;
    uint32_t now = millis();
    if ((now - last_ms) < 1000u)
    {
        return;
    }
    last_ms = now;

//    g_telem_request = 0u;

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

    s_tx[0] = 0x1u;                           // motor number
    s_tx[1] = (uint8_t)(g_batt_cV  >> 8); 	  //voltage
    s_tx[2] = (uint8_t)g_batt_cV; 			  //voltage
    s_tx[3] = (uint8_t)(g_curr_cA  >> 8);     //current
    s_tx[4] = (uint8_t)g_curr_cA; 			  //current
    s_tx[5] = (uint8_t)(g_used_mAh >> 8);     //mAh
    s_tx[6] = (uint8_t)g_used_mAh; 			  //mAh
    s_tx[7] = (uint8_t)(erpm100 >> 8);
    s_tx[8] = (uint8_t)(erpm100 & 0xFFu);
    s_tx[9] = crc8_kiss(s_tx, 9u);

    g_tx_calls++;
    g_tx_last = (int)HAL_UART_Transmit(&huart1, s_tx, 10u, 5u);
    if (g_tx_last == (int)HAL_OK)
    {
        g_tx_ok++;
    }

    //HAL_UART_Transmit(&huart1, s_tx, 10u, 5u);
}



void Sense_Init(void)
{
    HAL_ADCEx_Calibration_Start(&hadc1);
    last_ms = millis();
    uint32_t sum = 0;
    for (int i = 0; i < 64; i++)
    {
        HAL_ADC_Start(&hadc1);
        HAL_ADC_PollForConversion(&hadc1, 1);
        (void)HAL_ADC_GetValue(&hadc1); // voltage
        HAL_ADC_PollForConversion(&hadc1, 1);
        sum += HAL_ADC_GetValue(&hadc1); // current
        HAL_ADC_Stop(&hadc1);
    }
    s_curr_offset = sum / 64u;
}

void Sense_Update(void)
{
    static uint32_t v_filt = 0, i_filt = 0;
    static uint64_t charge_cA_ms = 0;


    uint32_t now = millis();
    uint32_t dt  = now - last_ms;
    if (dt < 5u)
    {
    	return;
    }
    last_ms = now;

    HAL_ADC_Start(&hadc1);
    if (HAL_ADC_PollForConversion(&hadc1, 1) != HAL_OK)
    {
    	HAL_ADC_Stop(&hadc1);
    	return;
    }

    uint32_t v_raw = HAL_ADC_GetValue(&hadc1);
    dbg_v_raw = v_raw;

    if (HAL_ADC_PollForConversion(&hadc1, 1) != HAL_OK)
    {
    	HAL_ADC_Stop(&hadc1);
    	return;
    }

    uint32_t i_raw = HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);
    dbg_i_raw  = i_raw;
    dbg_offset = s_curr_offset;

    // voltage
    if (v_filt == 0u)
	{
    	v_filt = v_raw << 6;
	}

    v_filt = v_filt - (v_filt >> 6) + v_raw;
    g_batt_cV = (uint16_t)(((v_filt >> 6) * 3630u) / 4095u);

    // current
    static bool     i_init = false;
    static int32_t  i_filt_q4 = 0;
    static int64_t  charge_cnt_ms = 0;

    int32_t i_s = (int32_t)i_raw - (int32_t)s_curr_offset;

    if (!i_init)
    {
    	i_filt_q4 = i_s << 4;
    	i_init = true;
    }

    i_filt_q4 += i_s - (i_filt_q4 >> 4);

    int32_t cA = (int32_t)(((int64_t)i_filt_q4 * 6600) / (4095 * 16));
    if (cA < 5) cA = 0;
    g_curr_cA = (uint16_t)cA;

    // consumption: integrate raw signed counts at full resolution
    charge_cnt_ms += (int64_t)i_s * (int64_t)dt;
    if (charge_cnt_ms < 0)
    {
    	charge_cnt_ms = 0;
    }

    // mAh = counts*ms * (6600 cA / 4095 counts) / 360000 (cA*ms per mAh)
    g_used_mAh = (uint16_t)((charge_cnt_ms * 6600LL) / (4095LL * 360000LL));
}


