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



//////////////////////////////////////////////////////////////
/// Function: CRC_crc16_ccitt
///
/// Description: Calculates the CRC check value for a transmission
///
///
/// Inputs: Data pointer to a buffer, Buffer length
///
///
/// Outputs: uint16_t CRC value
///
///
///////////////////////////////////////////////////////////////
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

//////////////////////////////////////////////////////////////
/// Function: CRC_dshot_crc
///
/// Description: Calculates the CRC value for the DSHOT
///
///
/// Inputs: uint16_t value in binary
///
///
/// Outputs: uint8_t crc
///
///
///////////////////////////////////////////////////////////////
uint8_t CRC_dshot_crc(uint16_t value)
{
	//Calculation retrieved from betaflight website
	return ((value ^ (value << 4) ^ (value >> 8)) & 0x0F);
}
