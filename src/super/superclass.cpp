#include "super/superclass.h"

// gamemd 0x6CC260 SuperClass::GetRechargeTime() const
int SuperClass::GetRechargeTime() const
{
	int time = CustomChargeTime;
	if (time == -1) {
		time = Type->RechargeTime;
	}
	return time;
}
