// Library Gamma 9 (Ares 0.D): the superweapon and team changes (gamma9.h):
// ParaDrop.Aircraft= for map-action teams
// (new/sidescountries/defaultcountry, defaultside), the hunter seekers'
// targets (new/superweapons/types/hunterseeker). The Unit Delivery rework
// is Gamma 1's delivery (gamma1supertypes.cpp).

#include "library/gamma9.h"

#include "library/gamma1.h"
#include "techno/technoclass.h"

namespace Library {
namespace Gamma9 {

int Team_Drop_Plane(HouseClass const * house, int plane)
{
	return In_Series() ? Gamma1::Drop_Plane(house, plane) : plane;
}

bool Hunter_Skips(TechnoClass const * techno)
{
	if (!In_Series() || techno == nullptr) {
		return false;
	}
	return techno->IsIronCurtained() || techno->BeingWarpedOut || techno->TemporalTargetingMe != nullptr;
}

} // namespace Gamma9
} // namespace Library
