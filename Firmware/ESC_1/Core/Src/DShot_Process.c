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
static e_ESCState = e_Beep1;


void DSHOTPROCESS_CustomCommandHandler(uint16_t Throttle)
{
	if(e_ESCState != e_Armed)
	{
		if(1 == Throttle && e_ESCState == e_Beep1)
		{
			e_ESCState = e_Beep2;
		}
		else if(2 == Throttle && e_ESCState == e_Beep2)
		{
			e_ESCState = e_Beep3;
		}
		else if(3 = Throttle && e_ESCState == e_Beep3)
		{
			e_ESCState = e_Armed;
		}
	}
	else
	{

	}
}

