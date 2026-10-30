#include "escTelem.h"
#include "main.h"
#include "cmsis_os.h"

#define ESC_PKT_LEN     10
#define ESC_RX_BUF_LEN  32
#define ESC_STALE_MS    2500

extern UART_HandleTypeDef huart1;

volatile HAL_StatusTypeDef g_dbg_start_status = (HAL_StatusTypeDef)0xFF;
volatile uint32_t g_dbg_start_calls = 0;
volatile uint32_t g_dbg_nvic_on     = 0xFF;
volatile uint32_t g_dbg_cb_any      = 0;


__attribute__((section(".dma_buffer"), aligned(32)))
static uint8_t rx_buf[ESC_RX_BUF_LEN];

static esc_telem_t latest;
static uint32_t good_count = 0;
static uint32_t bad_count  = 0;

static uint8_t crc8(const uint8_t *buf, uint8_t len)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
    }
    return crc;
}

static void start_rx(void)
{
    g_dbg_start_calls++;
    __HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF | UART_CLEAR_NEF |
                                   UART_CLEAR_FEF  | UART_CLEAR_IDLEF);
    __HAL_UART_SEND_REQ(&huart1, UART_RXDATA_FLUSH_REQUEST);

    g_dbg_start_status = HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_buf, ESC_RX_BUF_LEN);
    if (g_dbg_start_status == HAL_OK)
    {
        __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
    }
}

void esc_telem_init(void)
{
    latest.last_update_ms = 0;
    start_rx();
}

void esc_telem_rx_event(uint16_t size)
{
    if (size >= ESC_PKT_LEN && (size % ESC_PKT_LEN) == 0)
    {
        const uint8_t *p = &rx_buf[size - ESC_PKT_LEN];

        if (crc8(p, 9) == p[9])
        {
            latest.motor_id       = p[0];
            latest.voltage        = (uint16_t)((p[1] << 8) | p[2]) / 100.0f;
            latest.current        = (uint16_t)((p[3] << 8) | p[4]) / 100.0f;
            latest.consumption    = (uint16_t)((p[5] << 8) | p[6]);
            latest.erpm           = (uint32_t)((p[7] << 8) | p[8]) * 100;
            latest.last_update_ms = HAL_GetTick();
            good_count++;
        }
        else
        {
            bad_count++;
        }
    }
    else
    {
    	// partial or garbled burst, just drop it
        bad_count++;
    }

    //re-arm
    start_rx();
}

void esc_telem_error(void)
{
    __HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF | UART_CLEAR_NEF | UART_CLEAR_FEF);
    bad_count++;
    start_rx();
}

bool esc_telem_get_latest(esc_telem_t *out)
{
    taskENTER_CRITICAL();
    *out = latest;
    taskEXIT_CRITICAL();

    return (out->last_update_ms != 0) &&
           ((HAL_GetTick() - out->last_update_ms) < ESC_STALE_MS);
}

uint32_t esc_telem_get_good_count(void)
{
	return good_count;
}

uint32_t esc_telem_get_bad_count(void)
{
	return bad_count;
}

// void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
// {
//     if (huart->Instance == USART1)
//     {
//         esc_telem_error();
//     }
// }

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    extern volatile uint32_t g_dbg_cb_any;
    g_dbg_cb_any++;

    if (huart->Instance == USART1)
    {
        esc_telem_rx_event(Size);
    }
}

