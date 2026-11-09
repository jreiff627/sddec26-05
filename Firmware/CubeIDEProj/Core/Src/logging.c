/*
 * logging.c
 *
 *  Created on: Nov 5, 2026
 *      Author: graci
 */
#include <string.h>
#include "logging.h"
#include "M24512.h"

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

int get_config_num( sw_config_e config_type, uint16_t * num)
{
    uint16_t len = get_size(config_type);
    uint16_t num_addr = get_addr(config_type);
    uint8_t buf[4];

    // Read value
    if ( M24512_ReadBytes(num_addr, buf, len) != 0 )
    {
        return -1;
    }

    uint32_t value = 0;
    for (uint16_t i = 0; i < len; i++)
    {
        // little endian
        value |= (uint32_t)buf[i] << (8U * i);
    }

    *num = (uint16_t) value;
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
        return -1;

    for (uint16_t i = 0; i < len; i++)
    {
        buf[i] = (uint8_t)((uint32_t)num >> (8U * i));
    }

    return M24512_WriteBytes(num_addr, buf, len);
}

// System Functions
///////////////////////////////////////////////////////////////
/// Function: clear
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
int clear( void )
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