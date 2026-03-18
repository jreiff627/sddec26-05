////////////////////////////////////////
// CRC calculation implementation
// Handles calculation of CRC checksums
//
//
//
// Initial Design by PZ 3/12/26
////////////////////////////////////////


#ifndef CRC_H_
#define CRC_H_

//includes//////////////
#include <stdint.h>
#include <stdio.h>
#include <stdio.h>
//Variables/////////////


//Structs///////////////

//enums/////////////////


//prototypes///////////////
uint16_t CRC_crc16_ccitt(uint8_t* data, uint16_t length);

uint8_t CRC_dshot_crc(uint16_t value);

#endif /* CRC_H_ */
