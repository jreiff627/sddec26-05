#include "BLDC_Comm.h"
#include "Motors.h"
#include "esc_id.h"


extern UART_HandleTypeDef huart1;
extern ADC_HandleTypeDef hadc1;
extern volatile uint32_t g_tx_calls;
extern volatile uint32_t g_tx_ok;
extern volatile int      g_tx_last;


#define TELEM_FRAME_LEN         10u
#define TELEM_PERIOD_MS         1000u
#define TELEM_SLOT_MS           20u      /* gap between motors; frame is ~1 ms at 115200 */
#define TELEM_SYNC_TIMEOUT_MS   (2u * TELEM_PERIOD_MS)

volatile uint8_t g_telem_request = 0u;
static uint8_t s_tx[TELEM_FRAME_LEN];
static uint8_t s_rx[16];

static volatile uint32_t s_sync_ms      = 0u;   // when the last motor-1 frame was heard
static volatile uint8_t  s_sync_seen    = 0u;
static volatile uint8_t  s_slot_pending = 0u;
static volatile uint32_t s_slot_due_ms  = 0u;
static uint32_t          s_telem_last_ms = 0u;

volatile uint32_t g_dbg_sync_count = 0u;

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

static void Telem_StartListening(void)
{
    HAL_HalfDuplex_EnableReceiver(&huart1);
    (void)HAL_UARTEx_ReceiveToIdle_IT(&huart1, s_rx, sizeof(s_rx));
}

void Telem_Init(void)
{
    s_telem_last_ms = millis();
    Telem_StartListening();
}

/* Fires when the line goes idle after receiving bytes (end of someone's frame) */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance != USART1)
    {
        return;
    }

    if ((Size == TELEM_FRAME_LEN)
     && (s_rx[0] == 1u)
     && (crc8_kiss(s_rx, TELEM_FRAME_LEN - 1u) == s_rx[TELEM_FRAME_LEN - 1u]))
    {
        const uint8_t  me  = EscId_MotorNum();
        const uint32_t now = millis();

        s_sync_ms   = now;
        s_sync_seen = 1u;
        g_dbg_sync_count++;

        if ((me >= 2u) && (me != ESC_MOTOR_UNKNOWN))
        {
            s_slot_due_ms  = now + ((uint32_t)(me - 1u) * TELEM_SLOT_MS);
            s_slot_pending = 1u;
        }
    }

    (void)HAL_UARTEx_ReceiveToIdle_IT(&huart1, s_rx, sizeof(s_rx));
}

/* Noise / collisions abort reception in HAL: restart it */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART1)
    {
        (void)HAL_UARTEx_ReceiveToIdle_IT(&huart1, s_rx, sizeof(s_rx));
    }
}

static void Telem_Send(void)
{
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

    s_tx[0] = EscId_MotorNum();               // motor number
    s_tx[1] = (uint8_t)(g_batt_cV  >> 8); 	  //voltage
    s_tx[2] = (uint8_t)g_batt_cV; 			  //voltage
    s_tx[3] = (uint8_t)(g_curr_cA  >> 8);     //current
    s_tx[4] = (uint8_t)g_curr_cA; 			  //current
    s_tx[5] = (uint8_t)(g_used_mAh >> 8);     //mAh
    s_tx[6] = (uint8_t)g_used_mAh; 			  //mAh
    s_tx[7] = (uint8_t)(erpm100 >> 8);
    s_tx[8] = (uint8_t)(erpm100 & 0xFFu);
    s_tx[9] = crc8_kiss(s_tx, 9u);

    /* stop listening, talk, go back to listening */
    (void)HAL_UART_AbortReceive(&huart1);
    HAL_HalfDuplex_EnableTransmitter(&huart1);

    g_tx_calls++;
    g_tx_last = (int)HAL_UART_Transmit(&huart1, s_tx, TELEM_FRAME_LEN, 5u);  // returns after last stop bit
    if (g_tx_last == (int)HAL_OK)
    {
        g_tx_ok++;
    }

    Telem_StartListening();
}

void Telem_Service(void)
{
    const uint8_t me = EscId_MotorNum();
    if ((me == 0u) || (me == ESC_MOTOR_UNKNOWN))
    {
        return;     // unknown board: stay off the shared line
    }

    if (huart1.gState != HAL_UART_STATE_READY)
    {
    	return;     // previous packet still going out
    }

    const uint32_t now  = millis();
    bool           send = false;

    if (me == 1u)
    {
        //clock
        send = ((now - s_telem_last_ms) >= TELEM_PERIOD_MS);
    }
    else
    {
        const bool synced = (s_sync_seen != 0u) && ((now - s_sync_ms) < TELEM_SYNC_TIMEOUT_MS);

        if (synced)
        {
            uint32_t prim = __get_PRIMASK();
            __disable_irq();
            if ((s_slot_pending != 0u) && ((int32_t)(now - s_slot_due_ms) >= 0))
            {
                s_slot_pending = 0u;
                send = true;
            }
            __set_PRIMASK(prim);
        }
        else
        {
            // motor 1 silent: free-run so we still report something
            send = ((now - s_telem_last_ms) >= TELEM_PERIOD_MS);
        }
    }

    if (send)
    {
        s_telem_last_ms = now;
        Telem_Send();
    }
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
