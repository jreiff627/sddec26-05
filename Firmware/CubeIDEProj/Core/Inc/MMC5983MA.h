#ifndef MMC5983MA_H_
#define MMC5983MA_H_

//includes//////////////
#include "main.h"
#include <stdint.h>

//Register Macros
#define MMC5983MA_CHIPID     0x2F
#define XOUT_MSB			 0x00
#define XOUT_LSB			 0x01
#define YOUT_MSB			 0x02
#define YOUT_LSB			 0x03
#define ZOUT_MSB			 0x04
#define ZOUT_LSB			 0x05
#define XYZOUT_2			 0x06
#define TEMP_OUT			 0x07
#define STATUS				 0x08

#endif /* MMC5983MA_H_ */
