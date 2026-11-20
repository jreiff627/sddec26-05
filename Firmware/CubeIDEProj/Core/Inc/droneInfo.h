/*
 * droneInfo.h
 *
 *  Created on: Sep 2, 2026
 *      Author: Grace White
 */

#ifndef INC_DRONEINFO_H_
#define INC_DRONEINFO_H_

#include <string.h>
#include <stdlib.h>
#include "logging.h"

#define DEFAULT_PILOT_NAME "¯\\_(ツ)_/¯"
#define DEFAULT_DRONE_NAME "DroneyMcDroneFace"

// Functions
void init_drone_info( void );
void set_pilot_name( const char * newPilotName, size_t newPilotNameLen );
void set_drone_name( const char * newDroneName, size_t newDroneNameLen );
char * get_pilot_name( void );
char * get_drone_name( void );

#endif /* INC_DRONEINFO_H_ */
