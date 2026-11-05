/*
 * droneInfo.c
 *
 *  Created on: Sep 2, 2026
 *      Author: Grace White
 */

#include "droneInfo.h"

//globals
char * pilotName;
char * droneName;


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
	char newCopy[STRING_SIZE + 1];

	if ( newPilotName == NULL || newPilotNameLen > STRING_SIZE )
	{
		return;
	}

	memcpy(newCopy, newPilotName, newPilotNameLen);
	newCopy[newPilotNameLen] = '\0';

	set_config_string(PILOT_NAME, newCopy);

	char * old = droneName;
	droneName = newCopy;
	free(old);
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
	char newCopy[STRING_SIZE + 1];

	if ( newDroneName == NULL || newDroneNameLen > STRING_SIZE )
	{
		return;
	}

	memcpy(newCopy, newDroneName, newDroneNameLen);
	newCopy[newDroneNameLen] = '\0';

	set_config_string(DRONE_NAME, newCopy);

	char * old = droneName;
	droneName = newCopy;
	free(old);
}
