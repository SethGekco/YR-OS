#include "pending/seams_lower.h"

#include "runtime/pending.h"

namespace Seam {

// pending 0x65E850 Create_Air_Reinforcement(HouseClass *, int, int, Mission, AbstractClass *, AbstractClass *, int, int, AirstrikeClass *) (?)
int Create_Air_Reinforcement(HouseClass * house, int aircraftType, int count, Mission mission,
	AbstractClass * target, AbstractClass * destination, int passengerType, int passengerCount,
	AirstrikeClass * airstrike)
{
	return Pending::Call<int>(0x65E850, house, aircraftType, count, mission, target, destination, passengerType,
		passengerCount, airstrike);
}

} // namespace Seam
