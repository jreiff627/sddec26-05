///////////////////////////////////////
// DShot command processing implementation
//
//
//
// Initial Design by PZ 3/19/26
////////////////////////////////////////
#ifndef DSHOTPROCESS_H_
#define DSHOTPROCESS_H_

//includes//////////////
#include <stdint.h>


//Variables/////////////


//Structs///////////////

//enums/////////////////

//enum to define the arming state of the ESC
typedef enum
{
	e_Beep1		= 0x0,
	e_Beep2		= 0x1,
	e_Beep3		= 0x2,
	e_Armed		= 0x3,
} e_ESCState;

typedef enum
{
	e_MotorSpinDirection1	=	0x07,
	e_MotorSpinDirection2	=	0x08,
} e_ThrottleCommand;

//prototypes///////////////

void DSHOTPROCESS_ArmingHandler(uint16_t Throttle);
void DSHOTPROCESS_CustomCommand(uint16_t Throttle);

#endif /* DSHOTPROCESS_H_ */
