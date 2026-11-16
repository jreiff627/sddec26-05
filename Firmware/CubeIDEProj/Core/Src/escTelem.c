#include "escTelem.h"

//extern UART_HandleTypeDef huart1;
extern osSemaphoreId_t EscTelemSemHandle;

__attribute__((section(".dma_buffer"), aligned(32)))
static uint8_t rx_buf[ESC_RX_BUF_LEN];

static esc_telem_t motors[ESC_NUM_MOTORS];   // index 0 = motor 1
static uint32_t good_count   = 0;
static uint32_t bad_count    = 0;
static uint32_t bad_id_count = 0;
static uint8_t  proc_buf[ESC_RX_BUF_LEN];
static volatile uint16_t proc_len;
volatile uint32_t dbg_rx_events  = 0;
volatile uint32_t dbg_errors     = 0;
volatile int32_t  dbg_rel_status = 99;

uint16_t min_cell_voltage;
uint16_t warning_cell_voltage;
uint16_t battery_capacity;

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
//    __HAL_UART_CLEAR_FLAG(&huart1, UART_CLEAR_OREF | UART_CLEAR_NEF |
//                                   UART_CLEAR_FEF  | UART_CLEAR_IDLEF);
//    __HAL_UART_SEND_REQ(&huart1, UART_RXDATA_FLUSH_REQUEST);
//
//    if (HAL_UARTEx_ReceiveToIdle_DMA(&huart1, rx_buf, ESC_RX_BUF_LEN) == HAL_OK)
//    {
//        __HAL_DMA_DISABLE_IT(huart1.hdmarx, DMA_IT_HT);
//    }
}

// decode one 10-byte packet into the right slot
static void decode_packet(const uint8_t *p)
{
    uint8_t id = p[0];
    if (id < 1 || id > ESC_NUM_MOTORS)
    {
        // CRC passed but the ID makes no sense
        bad_id_count++;
        if ( dshot_get_telemetry_enabled() == TELEM_ENABLE )
        {
            log_write(LOG_ERROR, ESC, ESC_BAD_PACKET, (uint8_t) bad_count);
        }        
        return;
    }

    esc_telem_t *m = &motors[id - 1];
    m->motor_id       = id;
    m->voltage        = (uint16_t)((p[1] << 8) | p[2]) / 100.0f;
    m->current        = (uint16_t)((p[3] << 8) | p[4]) / 100.0f;
    m->consumption    = (uint16_t)((p[5] << 8) | p[6]);
    m->erpm           = (uint32_t)((p[7] << 8) | p[8]) * 100;
    m->last_update_ms = HAL_GetTick();

    if ( dshot_get_telemetry_enabled() == TELEM_ENABLE )
    {
        if (m->voltage <= min_cell_voltage)
        {
            log_write(LOG_ERROR, ESC, ESC_MIN_CELL_VOLT, (uint8_t) m->voltage);
        }
        else if (m->voltage <= warning_cell_voltage)
        {
            log_write(LOG_WARNING, ESC, ESC_WARN_CELL_VOLT, (uint8_t) m->voltage);
        }

        log_write(LOG_WARNING, ESC, ESC_ERPM, (uint8_t) m->motor_id);
        log_write(LOG_WARNING, ESC, ESC_ERPM, (uint8_t) m->voltage);
        log_write(LOG_WARNING, ESC, ESC_ERPM, (uint8_t) m->current);
        log_write(LOG_WARNING, ESC, ESC_ERPM, (uint8_t) m->consumption);
        log_write(LOG_WARNING, ESC, ESC_ERPM, (uint8_t) m->erpm);
    }    
}

void esc_telem_init(void)
{
    uint16_t val;

    //Grab voltages and battery capacity from EEPROM
    if ( get_config_num(MIN_CELL_VOLTS, &val) == 0 )
	{
		min_cell_voltage = (uint16_t) val;
	}
	else
	{
		min_cell_voltage = MIN_CELL_VOLTAGE;
	}

    if ( get_config_num(WARNING_CELL_VOLTS, &val) == 0 )
	{
		warning_cell_voltage = (uint16_t) val;
	}
	else
	{
		warning_cell_voltage = WARNING_CELL_VOLTAGE;
	}

    if ( get_config_num(BATTERY_CAPACITY, &val) == 0 )
	{
		battery_capacity = (uint16_t) val;
	}
	else
	{
		battery_capacity = BATT_CAPACITY;
	}

    start_rx();
}


void esc_telem_process(void)
{
    uint8_t  buf[ESC_RX_BUF_LEN];
    uint16_t size;

    taskENTER_CRITICAL();
    size = proc_len;
    memcpy(buf, proc_buf, size);
    taskEXIT_CRITICAL();

    if (size < ESC_PKT_LEN || (size % ESC_PKT_LEN) != 0)
    {
    	bad_count++;
    	return;
    }

    for (uint16_t off = 0; off < size; off += ESC_PKT_LEN)
    {
        const uint8_t *p = &buf[off];
        if (crc8(p, 9) == p[9])
        {
            taskENTER_CRITICAL();
            decode_packet(p);
            taskEXIT_CRITICAL();
            good_count++;
        } else {
            bad_count++;
            if ( dshot_get_telemetry_enabled() == TELEM_ENABLE )
            {
                log_write(LOG_ERROR, ESC, ESC_BAD_CRC, (uint8_t) bad_count);
            }
        }
    }
}

// runs once per burst from the ESC(s)
void esc_telem_rx_event(uint16_t size)
{
    dbg_rx_events++;
    if (size > ESC_RX_BUF_LEN)
    {
    	size = ESC_RX_BUF_LEN;
    }
    memcpy(proc_buf, rx_buf, size);
    proc_len = size;
    start_rx();
    osSemaphoreRelease(EscTelemSemHandle);
}

//restart it on error
void esc_telem_error(void)
{
    dbg_errors++;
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

// Battery getters
uint16_t get_min_cell_volt( void )
{
    return min_cell_voltage;
}

uint16_t get_warning_cell_volt( void )
{
    return warning_cell_voltage;
}

uint16_t get_batt_capacity( void )
{
    return battery_capacity;
}

// Battery setters
void set_min_cell_volt( uint16_t mvolts )
{
    if ( set_config_num(MIN_CELL_VOLTS, mvolts) != 0 )
	{
		return;
	}

    min_cell_voltage = mvolts;
}

void set_warning_cell_volt( uint16_t mvolts )
{
    if ( set_config_num(WARNING_CELL_VOLTS, mvolts) != 0 )
	{
		return;
	}

    warning_cell_voltage = mvolts;
}

void set_batt_capacity( uint16_t mvolts )
{
    if ( set_config_num(BATTERY_CAPACITY, mvolts) != 0 )
	{
		return;
	}

    battery_capacity = mvolts;
}