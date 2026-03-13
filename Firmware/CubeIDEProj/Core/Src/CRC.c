////////////////////////////////////////
// CRC calculation implementation
// Handles calculation of CRC checksums
//
//
//
// Initial Design by PZ 3/12/26
////////////////////////////////////////

#include "CRC.h"

//defines/////////////


//variables////////////


uint16_t CRC_crc16_ccitt(uint8_t* data, uint16_t length)
{
    uint16_t crc = 0xFFFFu;
    uint16_t poly = 0x1021u; // Standard CCITT polynomial
    uint16_t i = 0u; //looping variable
    uint8_t j = 0u; //looping variable

    for (i = 0; i < length; i++)
    {
        crc ^= (data[i] << 8); // XOR with the current byte

        for (j = 0; j < 8; j++)
        {
            if (crc & 0x8000)
            {
                crc = (crc << 1) ^ poly;
            }
            else
            {
                crc <<= 1;

            }
        }
    }

    return crc;
}
