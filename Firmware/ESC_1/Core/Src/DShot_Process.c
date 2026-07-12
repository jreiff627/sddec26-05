////////////////////////////////////////
// DShot command processing implementation
//
//
//
// Initial Design by PZ 3/19/26
////////////////////////////////////////


#include "DShot_Process.h"

//defines/////////////

//variables////////////
static e_ESCState ArmState = e_Beep1;




void DSHOTPROCESS_ArmingHandler(uint16_t Throttle)
{
	if(ArmState != e_Armed)
	{
		if(1 == Throttle && ArmState == e_Beep1)
		{
			ArmState = e_Beep2;
		}
		else if(2 == Throttle && ArmState == e_Beep2)
		{
			ArmState = e_Beep3;
		}
		else if(3 == Throttle && ArmState == e_Beep3)
		{
			ArmState = e_Armed;
		}
	}
	else
	{

	}
}

void DSHOTPROCESS_CustomCommand(uint16_t Throttle)
{
	e_ThrottleCommand Cmd = Throttle;

	if(Cmd >= 1 && Cmd <= 3)
	{
		DSHOTPROCESS_ArmingHandler(Throttle);
	}

	switch(Cmd)
	{
		case(e_MotorSpinDirection1):
		{
			//command motor direction
			break;
		}
		case(e_MotorSpinDirection2):
		{
			//command motor direction
			break;
		}

	}
}

