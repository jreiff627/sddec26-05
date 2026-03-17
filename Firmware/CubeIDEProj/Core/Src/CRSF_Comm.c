#include "CRSF_Comm.h"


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
