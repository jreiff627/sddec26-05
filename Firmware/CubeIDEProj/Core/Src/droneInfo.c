/*
 * droneInfo.c
 *
 *  Created on: Sep 2, 2026
 *      Author: Grace White
 */

#include "droneInfo.h"

//globals
static char pilotName[STRING_SIZE + 1];
static char droneName[STRING_SIZE + 1];

///////////////////////////////////////////////////////////////
/// Function: init_drone_info
///
/// Description: Initializes the default name of the pilot
/// and the drone.
///
/// Inputs:
/// None
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void init_drone_info( void )
{
	char buf[STRING_SIZE + 1];

	// Pilot name
	if ( get_config_string(PILOT_NAME, buf) == 0 && buf[0] != '\0' )
	{
		set_pilot_name(buf, strlen(buf));
	}
	else
	{
		set_pilot_name(DEFAULT_PILOT_NAME, strlen(DEFAULT_PILOT_NAME));
	}

	// Drone name
	if ( get_config_string(DRONE_NAME, buf) == 0 && buf[0] != '\0' )
	{
		set_drone_name(buf, strlen(buf));
	}
	else
	{
		set_drone_name(DEFAULT_DRONE_NAME, strlen(DEFAULT_DRONE_NAME));
	}
}


///////////////////////////////////////////////////////////////
/// Function: get_pilot_name
///
/// Description: Returns the name of the pilot.
///
/// Inputs:
/// None
///
/// Outputs:
/// pilotName
///
///////////////////////////////////////////////////////////////
char * get_pilot_name( void )
{
	return pilotName;
}


///////////////////////////////////////////////////////////////
/// Function: get_drone_name
///
/// Description: Returns the name of the drone.
///
/// Inputs:
/// None
///
/// Outputs:
/// droneName
///
///////////////////////////////////////////////////////////////
char * get_drone_name( void )
{
	return droneName;
}


///////////////////////////////////////////////////////////////
/// Function: set_pilot_name
///
/// Description: Sets the new name of the pilot.
///
/// Inputs:
/// newPilotName, newPilotNameLen
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void set_pilot_name( const char * newPilotName, size_t newPilotNameLen )
{
	if (newPilotName == NULL || newPilotNameLen > STRING_SIZE)
	{
		return;
	}

    char tmp[STRING_SIZE + 1];
    memcpy(tmp, newPilotName, newPilotNameLen);
    tmp[newPilotNameLen] = '\0';

    if (set_config_string(PILOT_NAME, tmp) != 0) return;
    memcpy(pilotName, tmp, newPilotNameLen + 1);
}


///////////////////////////////////////////////////////////////
/// Function: set_drone_name
///
/// Description: Sets the new name of the drone.
///
/// Inputs:
/// newDroneName, newDroneNameLen
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void set_drone_name( const char * newDroneName, size_t newDroneNameLen )
{
	if (newDroneName == NULL || newDroneNameLen > STRING_SIZE)
	{ 
		return;
	}

    char tmp[STRING_SIZE + 1];
    memcpy(tmp, newDroneName, newDroneNameLen);
    tmp[newDroneNameLen] = '\0';

    if (set_config_string(DRONE_NAME, tmp) != 0) return;
    memcpy(droneName, tmp, newDroneNameLen + 1);
}
