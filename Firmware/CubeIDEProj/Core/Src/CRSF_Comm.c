#include "CRSF_Comm.h"

extern UART_HandleTypeDef huart2;
volatile uint32_t crsf_packet_count = 0; //FIXME for debugging
volatile uint32_t crsf_rx_byte_count = 0; //FIXME for debugging
volatile uint32_t crsf_rx_EE_byte = 0; //FIXME for debugging
volatile uint32_t first_byte_seen = 0;
volatile uint8_t raw_byte_log[64];
volatile uint8_t raw_log_idx = 0;
volatile uint32_t crsf_last_valid_tick = 0;
volatile uint8_t  crsf_valid_seen = 0;
volatile uint32_t crsf_uart_err_count = 0;
volatile uint32_t crsf_uart_err_code  = 0;

volatile uint16_t throttle = 0;
volatile uint16_t roll = 0;
volatile uint16_t pitch = 0;
volatile uint16_t yaw = 0;

int stick_min;
int stick_max;
int stick_center; 



//-------------------------- Processing Data/Packets Functions --------------------------
 crsf_channels_t   crsf_channels;
 crsf_link_stats_t crsf_link_stats;
 crsf_battery_t    crsf_battery;
 static uint8_t rx_byte;


 //////////////////////////////////////////////////////////////
 /// Function: crsf_uart_init
 ///
 /// Description:
 /// Primes the first UART interrupt-driven single-byte receive.
 /// Call once from main() after MX_USART2_UART_Init() has
 /// completed. Each received byte will trigger
 /// HAL_UART_RxCpltCallback() which immediately re-arms for
 /// the next byte, creating a continuous receive chain.
 ///
 /// Inputs:
 /// None
 ///
 /// Outputs:
 /// None
 ///////////////////////////////////////////////////////////////
 void crsf_uart_init(void)
 {
    //Get stick range from EEPROM
    int min_val, center_val, max_val;

    if ( get_config_num(STICK_MIN, &min_val) == 0 )
    {
        stick_min = min_val;
    }
    else
    {
        stick_min = STICK_MIN_VAL;
    }

    if ( get_config_num(STICK_CENTER, &center_val) == 0 )
    {
        stick_center = center_val;
    }
    else
    {
        stick_center = STICK_CENTER_VAL;
    }

    if ( get_config_num(STICK_MAX, &max_val) == 0 )
    {
        stick_max = max_val;
    }
    else
    {
        stick_max = STICK_MAX_VAL;
    }

    HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
 }

//////////////////////////////////////////////////////////////
/// Function: crsf_crc8
///
/// Description:
/// Computes an 8-bit CRC over a block of data using the
/// DVB-S2 polynomial (0xD5). The CRC is calculated across
/// the Type and Payload bytes of a CRSF frame only.
/// The Sync and Length bytes are excluded.
///
/// Inputs:
/// *data  - Pointer to the first byte to include in the CRC (Type Byte)
/// len - Number of bytes to process
///
/// Outputs:
/// uint8_t - Computed 8-bit CRC value to be  compared against
///  or appended as the final byte of the frame
///////////////////////////////////////////////////////////////
uint8_t crsf_crc8(const uint8_t *data, uint8_t len)
{
    uint8_t crc = 0;
    for (uint8_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x80)
                crc = (crc << 1) ^ 0xD5;
            else
                crc <<= 1;
        }
    }
    return crc;
}

//////////////////////////////////////////////////////////////
/// Function: crsf_parse_byte
///
/// Description:
/// Feeds one byte at a time into the CRSF frame state machine.
/// Should be called from your UART receive interrupt or DMA
/// byte-complete callback. Internally tracks sync, length,
/// and payload accumulation. When a complete frame is received
/// and its CRC is valid, crsf_handle_frame() is called
/// automatically.
///
/// Inputs:
/// byte - The next raw byte received from the UART RX line
///
/// Outputs:
/// None - Frame handling is triggered internally on completion
///////////////////////////////////////////////////////////////
void crsf_parse_byte(uint8_t byte)
{
    static crsf_parse_state_t state  = CRSF_STATE_WAIT_SYNC;
    static crsf_frame_t       frame;
    static uint8_t            buf_idx      = 0;
    static uint8_t            expected_len = 0;

    switch (state)
    {
        case CRSF_STATE_WAIT_SYNC:
        	first_byte_seen = byte;
            if (byte == CRSF_SYNC_BYTE)
            {
                frame.sync = byte;
                state = CRSF_STATE_READ_LEN;
            }
            else if (byte == 0xEE)
            {
            	crsf_rx_EE_byte++;
            }
            break;

        case CRSF_STATE_READ_LEN:
            if (byte < 2 || byte > CRSF_MAX_PACKET_LEN + 2)
            {
                // Invalid length
                state = CRSF_STATE_WAIT_SYNC;
                break;
            }

            frame.len    = byte;
            expected_len = byte;
            buf_idx      = 0;
            state        = CRSF_STATE_READ_PAYLOAD;
            break;

        case CRSF_STATE_READ_PAYLOAD:
            if (buf_idx >= expected_len)
            {  // overflow guard
                state = CRSF_STATE_WAIT_SYNC;
                break;
            }

            ((uint8_t *)&frame.type)[buf_idx++] = byte;

            if (buf_idx >= expected_len)
            {
                // Last byte is the CRC
                uint8_t rx_crc   = ((uint8_t *)&frame.type)[expected_len - 1];
                uint8_t calc_crc = crsf_crc8((uint8_t *)&frame.type, expected_len - 1);

                if (rx_crc == calc_crc)
                {
                	crsf_last_valid_tick = HAL_GetTick();
                	crsf_valid_seen = 1;
                    crsf_handle_frame(&frame, expected_len - 2);
                }

                state = CRSF_STATE_WAIT_SYNC;
            }
            break;

        default:
            state = CRSF_STATE_WAIT_SYNC;
            break;
    }
}

//////////////////////////////////////////////////////////////
/// Function: crsf_to_us
///
/// Description:
/// Converts a raw 11-bit CRSF channel value to a standard
/// RC pulse width in microseconds. The CRSF raw range of
/// 172–1811 maps linearly to 1000–2000 us, with 992 being
/// the nominal center (1500 us).
///
/// Inputs:
/// raw - 11-bit raw channel value from the packed payload
///
/// Outputs:
/// uint16_t - Pulse width in microseconds (1000–2000 us)
///////////////////////////////////////////////////////////////
uint16_t crsf_to_us(uint16_t raw)
{
    return (uint16_t)(((raw - 172) * 1000) / 1639) + 1000;
}

//////////////////////////////////////////////////////////////
/// Function: crsf_process_rc_channels
///
/// Description:
/// Unpacks the 22-byte RC channels payload (frame type 0x16)
/// into 16 individual 11-bit channel values and converts
/// each to standard microsecond pulse widths (1000–2000 us).
/// Results are written into the global crsf_channels struct
/// for use by the rest of the application.
///
/// Inputs:
/// *payload    - Pointer to the raw channel payload bytes
/// payload_len - Length of payload in bytes (expected: 22)
///
/// Outputs:
/// None - Results written to the global crsf_channels struct
///////////////////////////////////////////////////////////////
void crsf_process_rc_channels(const uint8_t *payload, uint8_t payload_len)
{
    if (payload_len < 22) return;

    crsf_channels_packed_t packed;
    memcpy(&packed, payload, sizeof(packed));

    crsf_channels.ch[0] = crsf_to_us(packed.ch0);
    crsf_channels.ch[1]  = crsf_to_us(packed.ch1);
    crsf_channels.ch[2]  = crsf_to_us(packed.ch2);
    crsf_channels.ch[3]  = crsf_to_us(packed.ch3);
    crsf_channels.ch[4]  = crsf_to_us(packed.ch4);
    crsf_channels.ch[5]  = crsf_to_us(packed.ch5);
    crsf_channels.ch[6]  = crsf_to_us(packed.ch6);
    crsf_channels.ch[7]  = crsf_to_us(packed.ch7);
    crsf_channels.ch[8]  = crsf_to_us(packed.ch8);
    crsf_channels.ch[9]  = crsf_to_us(packed.ch9);
    crsf_channels.ch[10] = crsf_to_us(packed.ch10);
    crsf_channels.ch[11] = crsf_to_us(packed.ch11);
    crsf_channels.ch[12] = crsf_to_us(packed.ch12);
    crsf_channels.ch[13] = crsf_to_us(packed.ch13);
    crsf_channels.ch[14] = crsf_to_us(packed.ch14);
    crsf_channels.ch[15] = crsf_to_us(packed.ch15);

    crsf_channels.updated = 1;
}

//////////////////////////////////////////////////////////////
/// Function: crsf_handle_frame
///
/// Description:
/// Dispatches a validated, fully-received CRSF frame to the
/// appropriate handler based on its type byte. Called
/// automatically by crsf_parse_byte() after CRC validation.
/// Add additional cases here as you need more frame types.
///
/// Inputs:
/// *frame       - Pointer to the fully populated CRSF frame
/// payload_len  - Length of the payload in bytes, excluding
///               the type byte and CRC byte
///
/// Outputs:
/// None
///////////////////////////////////////////////////////////////
void crsf_handle_frame(const crsf_frame_t *frame, uint8_t payload_len)
{
	crsf_packet_count++; //FIXME DEBUGGER VAR

    switch (frame->type)
    {
        case CRSF_FRAMETYPE_RC_CHANNELS_PACKED:
            crsf_process_rc_channels(frame->payload, payload_len);
            break;

        case CRSF_FRAMETYPE_LINK_STATISTICS:
            crsf_process_link_stats(frame->payload, payload_len);
            break;

        case CRSF_FRAMETYPE_BATTERY_SENSOR:
           crsf_process_battery(frame->payload, payload_len);
            break;

        default:
            //unhandled frame type
            break;
    }
}

//////////////////////////////////////////////////////////////
/// Function: crsf_process_link_stats
///
/// Description:
/// Parses the link statistics payload (frame type 0x14) and
/// writes RSSI, link quality (LQ), SNR, and TX power into
/// the global crsf_link_stats struct. Useful for telemetry
/// display or failsafe logic based on signal quality.
///
/// Inputs:
/// *payload    - Pointer to the raw link statistics payload
/// payload_len - Length of payload in bytes (expected: 10)
///
/// Outputs:
/// None - Results written to the global crsf_link_stats struct
///////////////////////////////////////////////////////////////
void crsf_process_link_stats(const uint8_t *payload, uint8_t payload_len)
{
    if (payload_len < 10) return;

    crsf_link_stats.uplink_rssi_ant1  = payload[0];
    crsf_link_stats.uplink_rssi_ant2  = payload[1];
    crsf_link_stats.uplink_lq         = payload[2];
    crsf_link_stats.uplink_snr        = (int8_t)payload[3];
    crsf_link_stats.active_antenna    = payload[4];
    crsf_link_stats.rf_mode           = payload[5];
    crsf_link_stats.uplink_tx_power   = payload[6];
    crsf_link_stats.downlink_rssi     = payload[7];
    crsf_link_stats.downlink_lq       = payload[8];
    crsf_link_stats.downlink_snr      = (int8_t)payload[9];
}

void crsf_process_battery(const uint8_t *payload, uint8_t payload_len)
{
    if (payload_len < 8) return;

    crsf_battery.voltage  = (uint16_t)((payload[0] << 8) | payload[1]);
    crsf_battery.current  = (uint16_t)((payload[2] << 8) | payload[3]);

    // 24-bit big-endian
    crsf_battery.capacity = (uint32_t)((payload[4] << 16) |(payload[5] << 8) | payload[6]);

    crsf_battery.remaining = payload[7];
}

int crsf_check_chip(void)
{
	return crsf_valid_seen && ((HAL_GetTick() - crsf_last_valid_tick) < 500);
}

//////////////////////////////////////////////////////////////
/// Function: HAL_UART_RxCpltCallback
///
/// Description:
/// Called automatically by HAL each time a byte is received.
/// Feeds the byte directly into the CRSF parser then
/// immediately re-arms the interrupt for the next byte.
/// This function executes in interrupt context — keep it
/// short and do not call any blocking HAL functions here.
///
/// Inputs:
/// *huart - Pointer to the UART handle that fired
///
/// Outputs:
/// None
///////////////////////////////////////////////////////////////
void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        crsf_rx_byte_count++;

        // FIXME Debugging
        if (raw_log_idx < 64)
            raw_byte_log[raw_log_idx++] = rx_byte;

        crsf_parse_byte(rx_byte);
        HAL_UART_Receive_IT(&huart2, &rx_byte, 1);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART2)
    {
        crsf_uart_err_count++;
        crsf_uart_err_code = huart->ErrorCode;

        __HAL_UART_CLEAR_OREFLAG(huart);
        __HAL_UART_CLEAR_FEFLAG(huart);
        __HAL_UART_CLEAR_NEFLAG(huart);
        __HAL_UART_CLEAR_PEFLAG(huart);

        HAL_UART_Receive_IT(huart, &rx_byte, 1);
    }

	if (huart->Instance == USART1)
	{
		esc_telem_error();
	}

}

void update_attitude( uint16_t new_throttle, uint16_t new_roll, uint16_t new_pitch, uint16_t new_yaw )
{
    throttle = new_throttle;
    roll = new_roll;
    pitch = new_pitch;
    yaw = new_yaw;
}

//-------------------------- USB Functions --------------------------

int get_link_quality(void)
{
    return crsf_link_stats.uplink_lq;
}

int get_RSSI(void)
{
    return crsf_link_stats.active_antenna 
                ? crsf_link_stats.uplink_rssi_ant1
                : crsf_link_stats.uplink_rssi_ant2;
}

int get_SNR(void)
{
    return crsf_link_stats.uplink_snr;
}

int get_TX_Power(void)
{
    return crsf_link_stats.uplink_tx_power;
}

int get_stick_min(void)
{
    return stick_min;
}

int get_stick_max(void)
{
    return stick_max;
}

int get_stick_center(void)
{
    return stick_center;
}

int stick_pct_to_us(int pct)
{
    if (pct < -100) pct = -100;
    if (pct >  100) pct =  100;
    return STICK_US_CENTER + pct * STICK_US_PER_PCT;
}

void set_stick_min(int data)
{
    set_config_num(STICK_MIN, data);
    stick_min = data;
}

void set_stick_max(int data)
{
    set_config_num(STICK_MAX, data);
    stick_max = data;
}

void set_stick_center(int data)
{
    set_config_num(STICK_CENTER, data);
    stick_center = data;
}

uint16_t get_throttle(void)
{
    return throttle;
}

uint16_t get_roll(void)
{
    return roll;
}

uint16_t get_pitch(void)
{
    return pitch;
}

uint16_t get_yaw(void)
{
    return yaw;
}
