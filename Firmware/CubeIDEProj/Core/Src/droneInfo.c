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
	set_pilot_name(PILOT_NAME, strlen(PILOT_NAME));
	set_drone_name(DRONE_NAME, strlen(DRONE_NAME));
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
	char * newCopy = malloc(newPilotNameLen + 1);

	memcpy(newCopy, newPilotName, newPilotNameLen);
	newCopy[newPilotNameLen] = '\0';

	char * old = pilotName;
	pilotName = newCopy;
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
	char * newCopy = malloc(newDroneNameLen + 1);

	memcpy(newCopy, newDroneName, newDroneNameLen);
	newCopy[newDroneNameLen] = '\0';

	char * old = droneName;
	droneName = newCopy;
	free(old);
}
