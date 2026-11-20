/*
 * logging.c
 *
 *  Created on: Nov 5, 2026
 *      Author: graci
 */
#include "logging.h"


uint32_t log_next_addr = FLIGHT_LOG_START_ADDR;

// Internal functions
uint16_t get_size( sw_config_e config_type )
{
    // The fall throughs are intentional 
    switch (config_type)
    {
        case ( DRONE_NAME ):
        case ( PILOT_NAME ):
        {
            return STRING_SIZE;
        }

        case ( MIN_CELL_VOLTS ):
        case ( WARNING_CELL_VOLTS ):
        case ( BATTERY_CAPACITY ):
        case ( STICK_MIN ):
        case ( STICK_CENTER ):
        case ( STICK_MAX ):
        {
            return RANGE_SIZE;
        }

        case ( MOTOR_DIR ):
        case ( ESC_PROTOCOL ):
        {
            return OPTION_SIZE;
        }

        default :
        {
            return 0;
        }
    }
}

uint16_t get_addr( sw_config_e config_type )
{ 
    switch (config_type)
    {
        case ( DRONE_NAME ):
        {
            return DRONE_NAME_ADDR;
        }
        case ( PILOT_NAME ):
        {
            return PILOT_NAME_ADDR;
        }
        case ( MIN_CELL_VOLTS ):
        {
            return MIN_CELL_VOLTAGE_ADDR;
        }
        case ( WARNING_CELL_VOLTS ):
        {
            return WARNING_CELL_VOLTAGE_ADDR;
        }
        case ( BATTERY_CAPACITY ):
        {
            return BATTERY_CAPACITY_ADDR;
        }
        case ( MOTOR_DIR ):
        {
            return MOTOR_DIR_ADDR;
        }
        case ( ESC_PROTOCOL ):
        {
            return ESC_PROTOCOL_ADDR;
        }
        case ( STICK_MIN ):
        {
            return STICK_MIN_ADDR;
        }
        case ( STICK_CENTER ):
        {
            return STICK_CENTER_ADDR;
        }
        case ( STICK_MAX ):
        {
            return STICK_MAX_ADDR;
        }
        default :
        {
            return 0;
        }
    }
}


// Getters
int get_config_string( sw_config_e config_type, char * buf )
{
    uint16_t len_addr = config_type == DRONE_NAME ? DRONE_NAME_LEN_ADDR: PILOT_NAME_LEN_ADDR;
    uint16_t str_addr = get_addr(config_type);
    uint8_t len;

    // Read string len
    if ( M24512_ReadByte(len_addr, &len) != 0 )
    {
        return -1;
    }

    // If len is greater than the string size, return on error
    if ( len > get_size(config_type) )
    {
        return -2;
    }

    // Read string
    if ( M24512_ReadBytes(str_addr, (uint8_t *) buf, len) != 0 )
    {
        return -3;
    }

    buf[len] = '\0';
    return 0;
}

int get_config_num(sw_config_e config_type, int *num)
{
    int len = (int)get_size(config_type);
    uint16_t num_addr = get_addr(config_type);
    uint8_t buf[4];

    if (num == NULL || len <= 0 || len > (int)sizeof(buf))
    {
        return -1;
    }

    // Read value
    if (M24512_ReadBytes(num_addr, buf, len) != 0)
    {
        return -1;
    }

    // Assemble little endian
    uint32_t value = 0;
    for (int i = 0; i < len; i++)
    {
        value |= (uint32_t)buf[i] << (8U * (unsigned)i);
    }

    // Sign-extend if the stored field is narrower than 32 bits
    if (len < 4 && (buf[len - 1] & 0x80U))
    {
        value |= ~0U << (8U * (unsigned)len);
    }

    *num = (int)(int32_t)value;
    return 0;
}


// Setters
int set_config_string( sw_config_e config_type, const char * str )
{
    uint16_t len_addr = config_type == DRONE_NAME ? DRONE_NAME_LEN_ADDR : PILOT_NAME_LEN_ADDR;
    uint16_t str_addr = get_addr(config_type);
    size_t   str_len;
    uint8_t  len;

    if ( str == NULL )
    {
        return -1;
    }

    // If the string is longer than the allocated space, return an error
    str_len = strlen(str);
    if ( str_len > get_size(config_type) )
    {
        return -2;
    }
    len = (uint8_t) str_len;

    // Write string characters (no terminator is stored)
    if ( M24512_WriteBytes(str_addr, (uint8_t *) str, len) != 0 )
    {
        return -3;
    }

    // Write string length
    if ( M24512_WriteBytes(len_addr, &len, 1) != 0 )
    {
        return -4;
    }

    return 0;
}

int set_config_num(sw_config_e config_type, int num)
{
    uint16_t len = get_size(config_type);
    uint16_t num_addr = get_addr(config_type);
    uint8_t  buf[4];

    if (len == 0 || len > sizeof(buf))
    {
        return -1;
    }

    // Make sure the value fits in 'len' bytes as a signed number
    if (len < 4)
    {
        int32_t max =  (int32_t)((1UL << (8U * len - 1U)) - 1U);
        int32_t min = -max - 1;

        if (num > max || num < min)
        {
            return -1;
        }
    }

    // Store little endian (two's complement)
    for (uint16_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)((uint32_t)num >> (8U * i));
    }

    return M24512_WriteBytes(num_addr, buf, len);
}

// Flight Log Functions
///////////////////////////////////////////////////////////////
/// Function: log_init
///
/// Description: Creates the log mutex and finds the first empty
/// slot in the flight log so new records are appended after the
/// existing ones. Call once after M24512_Init(). Call again
/// after clear_logs() to reset the write pointer.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success, -1 on an I2C read error
///////////////////////////////////////////////////////////////
int log_init(void)
{
    uint32_t end;

    int ret = log_find_end(&end);
    if (ret == -1) 
    {
        return -1;
    }

    log_next_addr = end;   // when full (-2)
    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: log_find_end
///
/// Description: Scans the flight log section of the EEPROM,
/// starting at FLIGHT_LOG_START_ADDR, and finds the first empty
/// record slot. A slot is empty when its first byte is 0xFF.
/// Valid records can never start with 0xFF because the type
/// field only holds 0 to 2. The scan reads in chunks of
/// LOG_SCAN_RECORDS records to limit I2C transactions.
///
/// Inputs:
/// end_addr - Pointer that receives the address of the first
///            empty slot (or the address just past the last
///            record if the log is full)
///
/// Outputs:
/// 0 on success, -1 on an I2C read error, -2 if the log is full
///////////////////////////////////////////////////////////////
int log_find_end(uint32_t *end_addr)
{
    uint8_t  buf[LOG_RECORD_BYTES * LOG_SCAN_RECORDS];
    uint32_t addr = FLIGHT_LOG_START_ADDR;

    while (addr + LOG_RECORD_BYTES <= M24512_MEM_SIZE)
    {
        uint32_t left = (M24512_MEM_SIZE - addr) / LOG_RECORD_BYTES;
        uint32_t n    = (left < LOG_SCAN_RECORDS) ? left : LOG_SCAN_RECORDS;

        if (M24512_ReadBytes((uint16_t)addr, buf, (uint16_t)(n * LOG_RECORD_BYTES)) != 0)
            return -1;

        for (uint32_t i = 0; i < n; i++)
        {
            if (buf[i * LOG_RECORD_BYTES] == LOG_EMPTY_BYTE)
            {
                *end_addr = addr + i * LOG_RECORD_BYTES;
                return 0;
            }
        }

        addr += n * LOG_RECORD_BYTES;
    }

    *end_addr = addr;
    return -2;   // full
}

///////////////////////////////////////////////////////////////
/// Function: log_write
///
/// Description: Builds an 8-byte flight log record (type,
/// filter, flag, data, then a 32-bit little endian tick count)
/// and appends it to the EEPROM. The body bytes (1-7) are
/// written first and the type byte (0) last, so a record only
/// appears once it is complete if power is lost mid-write.
/// Blocks on I2C (about 5 ms per write), so call it from a
/// task and never from an ISR.
///
/// Inputs:
/// type   - INFO, WARNING or ERROR
/// filter - ESC, DSHOT, QUATERNION, ELRS, USBC or PERIPHERAL
/// flag   - Flag number (meaning depends on the filter)
/// data   - Data byte stored with the record
///
/// Outputs:
/// 0 on success, -1 on a bad argument, -2 if the log is full,
/// -3 on an I2C/write error
///////////////////////////////////////////////////////////////
int log_write( uint8_t type, uint8_t filter, uint8_t flag, uint8_t data )
{
    uint8_t rec[LOG_RECORD_BYTES];

    // type must stay 0-2 so a real record never starts with 0xFF
    if ( type > ERROR || filter > PERIPHERAL )
    {
        return -1;
    }

    uint32_t ticks = HAL_GetTick();

    rec[LOG_TYPE_POS]   = type;
    rec[LOG_FILTER_POS] = filter;
    rec[LOG_FLAG_POS]   = flag;
    rec[LOG_DATA_POS]   = data;
    for ( uint8_t i = 0; i < LOG_TICKS_BYTES; i++ )
    {
        rec[LOG_TICKS_POS + i] = (uint8_t)( ticks >> (8U * i) );
    }

    if ( osMutexAcquire(log_mutexHandle, 20) != osOK )
    {
        // log busy
        // drop the record instead of blocking the caller
        return -2;
    }

    int ret = 0;
    if ( log_next_addr + LOG_RECORD_BYTES > M24512_MEM_SIZE )
    {
        ret = -3;
    }
    else if ( M24512_WriteBytes((uint16_t)(log_next_addr + 1U), &rec[1], LOG_RECORD_BYTES - 1U) != 0 ||
              M24512_WriteBytes((uint16_t) log_next_addr,       &rec[0], 1U) != 0 )
    {
        ret = -4;
    }
    else
    {
        log_next_addr += LOG_RECORD_BYTES;
    }

    osMutexRelease(log_mutexHandle);
    return ret;
}

///////////////////////////////////////////////////////////////
/// Function: log_get_record_count
///
/// Description: Returns the number of records currently stored
/// in the flight log. The count comes from the write pointer
/// found by log_init() and advanced by log_write(), so no
/// EEPROM read is needed.
///
/// Inputs:
/// None
///
/// Outputs:
/// Number of records stored (0 if the log is empty)
///////////////////////////////////////////////////////////////
uint32_t log_get_record_count( void )
{
    return (log_next_addr - FLIGHT_LOG_START_ADDR) / LOG_RECORD_BYTES;
}

///////////////////////////////////////////////////////////////
/// Function: log_get_packet_count
///
/// Description: Returns how many JSON packets are needed to
/// send the whole flight log, at LOG_RECORDS_PER_PACKET records
/// per packet. The last packet may hold fewer records.
///
/// Inputs:
/// None
///
/// Outputs:
/// Number of packets (0 if the log is empty)
///////////////////////////////////////////////////////////////
uint32_t log_get_packet_count( void )
{
    return (log_get_record_count() + LOG_RECORDS_PER_PACKET - 1U) / LOG_RECORDS_PER_PACKET;
}

///////////////////////////////////////////////////////////////
/// Function: log_read_packet
///
/// Description: Reads one packet's worth of records from the
/// EEPROM in a single burst and converts the raw bytes to an
/// upper-case hex string (16 characters per record) that can be
/// placed in a JSON string field. Each record is 8 bytes: type,
/// filter, flag, data, then ticks (4 bytes, little endian).
/// Uses a static scratch buffer, so only one task may call it
/// at a time.
///
/// Inputs:
/// packet      - Packet index, starting at 0
/// hex_out     - Output buffer for the null-terminated hex string
/// hex_size    - Size of hex_out in bytes (must be at least
///               LOG_PACKET_RAW_BYTES * 2 + 1)
/// records_out - Receives the number of records in this packet
///
/// Outputs:
/// 0 on success, -1 on a bad argument or packet out of range,
/// -2 on an I2C read error
///////////////////////////////////////////////////////////////
int log_read_packet( uint32_t packet, char * hex_out, uint16_t hex_size, uint16_t * records_out )
{
    static uint8_t raw[LOG_PACKET_RAW_BYTES];   // static: keeps it off the task stack
    static const char hex[] = "0123456789ABCDEF";

    if ( hex_out == NULL || records_out == NULL ||
         hex_size < (LOG_PACKET_RAW_BYTES * 2U + 1U) )
    {
        return -1;
    }

    uint32_t total = log_get_record_count();
    uint32_t first = packet * LOG_RECORDS_PER_PACKET;

    // Packet index is past the end of the log
    if ( first >= total )
    {
        return -1;
    }

    // The last packet may be partial
    uint32_t n = total - first;
    if ( n > LOG_RECORDS_PER_PACKET )
    {
        n = LOG_RECORDS_PER_PACKET;
    }

    uint32_t addr  = FLIGHT_LOG_START_ADDR + first * LOG_RECORD_BYTES;
    uint16_t bytes = (uint16_t)(n * LOG_RECORD_BYTES);

    // One sequential burst read for the whole packet
    if ( M24512_ReadBytes((uint16_t) addr, raw, bytes) != 0 )
    {
        return -2;
    }

    // Raw bytes to hex text
    for ( uint16_t i = 0; i < bytes; i++ )
    {
        hex_out[2U * i]      = hex[raw[i] >> 4];
        hex_out[2U * i + 1U] = hex[raw[i] & 0x0F];
    }
    hex_out[2U * bytes] = '\0';

    *records_out = (uint16_t) n;
    return 0;
}

// System Functions
///////////////////////////////////////////////////////////////
/// Function: clear_logs
///
/// Description: Fills the EEPROM with 0xFF from 
/// FLIGHT_LOG_START_ADDR to the end of the chip. Bytes before
/// startAddr are untouched. An erased EEPROM reads as 0xFF,
/// so this puts the stored config back to its blank state.
///
/// Inputs:
/// None
///
/// Outputs:
/// 0 on success, -1 on a bad address or an I2C/write error
///////////////////////////////////////////////////////////////
int clear_logs( void )
{
    uint8_t  blank[M24512_PAGE_SIZE];
    uint32_t addr = FLIGHT_LOG_START_ADDR;

    memset(blank, 0xFF, sizeof(blank));

    while (addr < M24512_MEM_SIZE)
    {
        // Stop each write at the end of the current page
        uint32_t bytesToPageEnd = M24512_PAGE_SIZE - (addr % M24512_PAGE_SIZE);
        uint32_t remaining      = M24512_MEM_SIZE - addr;
        uint16_t chunk          = (uint16_t)((remaining < bytesToPageEnd) ? remaining : bytesToPageEnd);

        if ( M24512_WriteBytes((uint16_t) addr, blank, chunk) != 0 )
        {
            return -1;
        }

        addr += chunk;
    }

    return 0;
}

///////////////////////////////////////////////////////////////
/// Function: get_log_usage
///
/// Description: Get the current adress of the flight log to
/// determine how much of the EEPROM is currently being used.
///
/// Inputs:
/// None
///
/// Outputs:
/// current address of the last written byte
///////////////////////////////////////////////////////////////
uint32_t get_log_usage( void )
{
    return log_next_addr;
}

///////////////////////////////////////////////////////////////
/// Function: get_total_log_size
///
/// Description: Get the number of bytes in the EEPROM.
///
/// Inputs:
/// None
///
/// Outputs:
/// Total bytes
///////////////////////////////////////////////////////////////
uint32_t get_total_log_size( void )
{
    return M24512_MEM_SIZE;
}
