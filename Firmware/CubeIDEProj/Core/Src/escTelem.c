#include "escTelem.h"
#include "main.h"
#include "cmsis_os.h"

#define ESC_PKT_LEN     10
#define ESC_RX_BUF_LEN  32
#define ESC_STALE_MS    2500
#define ESC_NUM_MOTORS  4

extern UART_HandleTypeDef huart1;

__attribute__((section(".dma_buffer"), aligned(32)))
static uint8_t rx_buf[ESC_RX_BUF_LEN];

static esc_telem_t motors[ESC_NUM_MOTORS];   // index 0 = motor 1
static uint32_t good_count   = 0;
static uint32_t bad_count    = 0;
static uint32_t bad_id_count = 0;


static uint8_t crc8(const uint8_t *buf, uint8_t len)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++)
    {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++)
        {
            crc = (crc & 0x80) ? (uint8_t)((crc << 1) ^ 0x07) : (uint8_t)(crc << 1);
        }
    }
    return crc;
}

// clear any leftover errors / stale byte, then start (or restart) the DMA receive
static void start_rx(void)
{
    __HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF | UART_CLEAR_NEF |
                                   UART_CLEAR_FEF  | UART_CLEAR_IDLEF);
    __HAL_UART_SEND_REQ(&huart1, UART_RXDATA_FLUSH_REQUEST);

    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_buf, ESC_RX_BUF_LEN) == HAL_OK)
    {
        __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
    }
}

// decode one 10-byte packet into the right slot
static void decode_packet(const uint8_t *p)
{
    uint8_t id = p[0];
    if (id < 1 || id > ESC_NUM_MOTORS)
    {
        // CRC passed but the ID makes no sense
        bad_id_count++;
        return;
    }

    esc_telem_t *m = &motors[id - 1];
    m->motor_id       = id;
    m->voltage        = (uint16_t)((p[1] << 8) | p[2]) / 100.0f;
    m->current        = (uint16_t)((p[3] << 8) | p[4]) / 100.0f;
    m->consumption    = (uint16_t)((p[5] << 8) | p[6]);
    m->erpm           = (uint32_t)((p[7] << 8) | p[8]) * 100;
    m->last_update_ms = HAL_GetTick();
}

void esc_telem_init(void)
{
    start_rx();
}

// runs once per burst from the ESC(s)
void esc_telem_rx_event(uint16_t size)
{
    if (size >= ESC_PKT_LEN && (size % ESC_PKT_LEN) == 0)
    {
        // decode all packets in the burst
        for (uint16_t off = 0; off < size; off += ESC_PKT_LEN)
        {
            const uint8_t *p = &rx_buf[off];
            if (crc8(p, 9) == p[9])
            {
                decode_packet(p);
                good_count++;
            }
            else
            {
                bad_count++;
            }
        }
    }
    else
    {
    	// partial or garbled burst
        bad_count++;
    }
    // re-arm
    start_rx();
}

//restart it on error
void esc_telem_error(void)
{
    bad_count++;
    start_rx();
}

//motor is 1..4. Returns true if that motor's data is fresh.
bool esc_telem_get_motor(uint8_t motor, esc_telem_t *out)
{
    if (motor < 1 || motor > ESC_NUM_MOTORS) return false;

    taskENTER_CRITICAL();
    *out = motors[motor - 1];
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

uint32_t esc_telem_get_bad_id_count(void)
{
	return bad_id_count;
}


// ---------------- HAL callbacks ----------------

void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t Size)
{
    if (huart->Instance == USART1)
    {
        esc_telem_rx_event(Size);
    }
}

//void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
//{
//    if (huart->Instance == USART1)
//    {
//        esc_telem_error();
//    }
//}
