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
	pilotName = PILOT_NAME;
	droneName = DRONE_NAME;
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
/// newPilotName
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void set_pilot_name( char * newPilotName )
{
	pilotName = newPilotName;
}


///////////////////////////////////////////////////////////////
/// Function: set_drone_name
///
/// Description: Sets the new name of the drone.
///
/// Inputs:
/// newDroneName
///
/// Outputs:
/// None
///
///////////////////////////////////////////////////////////////
void set_drone_name( char * newDroneName )
{
	droneName = newDroneName;
}
